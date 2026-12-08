#include "il2cpp.hpp"
#include "util.hpp"
#include <dlfcn.h>
#include <elf.h>
#include <link.h>
#include <string.h>
#include <stdio.h>

Il2CppApi il2cpp;

extern uint64_t g_il2cpp_base; // defined in game.cpp

// Unity loads libil2cpp.so via System.loadLibrary => RTLD_LOCAL, so its
// exports are NOT in the global scope and dlsym(RTLD_DEFAULT) fails.
// Look up through the library's own handle instead (RTLD_NOLOAD reuses the
// already-loaded instance).
//
// When we are injected (JsHook/NativeLib/Zygisk) the game may load its libs
// straight out of a split APK (extractNativeLibs=false). In that case even
// dlopen("libil2cpp.so") fails, because our .so lives in the default linker
// namespace while the app's libs live in its classloader namespace.
// So we also parse the already-mapped image ourselves: find the module via
// dl_iterate_phdr / proc maps, walk DT_SYMTAB, and read the symbol table.
static void* g_il2cpp_handle = nullptr;

void* il2cpp_lib_handle() { return g_il2cpp_handle; }

static void* open_il2cpp_handle() {
    void* h = dlopen("libil2cpp.so", RTLD_NOLOAD | RTLD_NOW);
    if (!h) h = dlopen("libil2cpp.so", RTLD_NOW);
    return h;
}

// ---------------------------------------------------------------- ELF lookup

static uint64_t  g_elf_base = 0;
static Elf64_Sym* g_elf_symtab = nullptr;
static const char* g_elf_strtab = nullptr;
static uint32_t  g_elf_symcount = 0;

static uint32_t gnu_hash_symcount(uint64_t gnu_addr) {
    const uint32_t* h = (const uint32_t*)gnu_addr;
    uint32_t nbuckets = h[0], symoffset = h[1], bloom_size = h[2];
    const uint32_t* buckets =
        (const uint32_t*)((const char*)gnu_addr + 16 + (uint64_t)bloom_size * sizeof(Elf64_Xword));
    uint32_t last = 0;
    for (uint32_t i = 0; i < nbuckets; i++)
        if (buckets[i] > last) last = buckets[i];
    if (last < symoffset) return symoffset;
    const uint32_t* chain = buckets + nbuckets;
    while ((chain[last - symoffset] & 1u) == 0) last++;
    return last + 1;
}

static void init_from_dyn(uint64_t base, const Elf64_Dyn* dyn) {
    if (g_elf_symtab || !base || !dyn) return;

    uint64_t symtab = 0, strtab = 0, hash = 0, gnu = 0;
    for (const Elf64_Dyn* d = dyn; d->d_tag != DT_NULL; d++) {
        switch (d->d_tag) {
            case DT_SYMTAB:   symtab = d->d_un.d_ptr; break;
            case DT_STRTAB:   strtab = d->d_un.d_ptr; break;
            case DT_HASH:     hash   = d->d_un.d_ptr; break;
            case DT_GNU_HASH: gnu    = d->d_un.d_ptr; break;
            default: break;
        }
    }
    if (!symtab || !strtab) return;
    // DT_* pointers are relocated to absolute addresses by the linker; be
    // defensive in case a loader left them relative.
    if (symtab < base) symtab += base;
    if (strtab < base) strtab += base;
    if (hash && hash < base) hash += base;
    if (gnu && gnu < base) gnu += base;

    uint32_t count = 0;
    if (hash) count = ((const uint32_t*)hash)[1];       // DT_HASH: nchain
    else if (gnu) count = gnu_hash_symcount(gnu);       // DT_GNU_HASH
    else return;

    g_elf_base = base;
    g_elf_symtab = (Elf64_Sym*)symtab;
    g_elf_strtab = (const char*)strtab;
    g_elf_symcount = count;
    LOGI("il2cpp: ELF table base=0x%llx syms=%u",
         (unsigned long long)base, count);
}

struct PhdrCtx { int found; };

static int phdr_cb(struct dl_phdr_info* info, size_t, void* ctx) {
    const Elf64_Phdr* ph = (const Elf64_Phdr*)info->dlpi_phdr;
    const Elf64_Dyn* dyn = nullptr;
    for (int i = 0; i < info->dlpi_phnum; i++) {
        if (ph[i].p_type == PT_DYNAMIC) {
            dyn = (const Elf64_Dyn*)(info->dlpi_addr + ph[i].p_vaddr);
            break;
        }
    }
    if (!dyn) return 0;

    const char* strtab = nullptr;
    for (const Elf64_Dyn* d = dyn; d->d_tag != DT_NULL; d++) {
        if (d->d_tag == DT_STRTAB) { strtab = (const char*)d->d_un.d_ptr; break; }
    }
    if (strtab && (uint64_t)strtab < info->dlpi_addr) strtab += info->dlpi_addr;

    if (strtab) {
        for (const Elf64_Dyn* d = dyn; d->d_tag != DT_NULL; d++) {
            if (d->d_tag == DT_SONAME) {
                const char* soname = strtab + d->d_un.d_val;
                if (soname && strstr(soname, "libil2cpp.so")) {
                    init_from_dyn(info->dlpi_addr, dyn);
                    ((PhdrCtx*)ctx)->found = 1;
                    return 1;
                }
                break;
            }
        }
    }
    return 0;
}

// Fallback: parse the ELF header at the base address taken from /proc/self/maps.
static void init_from_base() {
    if (g_elf_symtab || !g_il2cpp_base) return;
    const Elf64_Ehdr* eh = (const Elf64_Ehdr*)g_il2cpp_base;
    if (memcmp(eh->e_ident, ELFMAG, SELFMAG) != 0) return;
    if (eh->e_machine != EM_AARCH64) return;
    const Elf64_Phdr* ph = (const Elf64_Phdr*)(g_il2cpp_base + eh->e_phoff);
    for (int i = 0; i < eh->e_phnum; i++) {
        if (ph[i].p_type == PT_DYNAMIC) {
            init_from_dyn(g_il2cpp_base, (const Elf64_Dyn*)(g_il2cpp_base + ph[i].p_vaddr));
            return;
        }
    }
}

static void init_elf_lookup() {
    if (g_elf_symtab) return;
    PhdrCtx ctx{0};
    dl_iterate_phdr(phdr_cb, &ctx);
    if (!ctx.found) init_from_base();
}

static void* elf_lookup(const char* name) {
    init_elf_lookup();
    if (!g_elf_symtab) return nullptr;
    for (uint32_t i = 1; i < g_elf_symcount; i++) {   // index 0 is the null sym
        const Elf64_Sym& s = g_elf_symtab[i];
        if (s.st_name == 0 || s.st_value == 0) continue;
        if (s.st_shndx == SHN_UNDEF) continue;
        if (strcmp(g_elf_strtab + s.st_name, name) == 0) {
            return (void*)(g_elf_base + s.st_value);
        }
    }
    return nullptr;
}

// Hard-coded export table (RVAs into libil2cpp.so, from the game's
// libil2cpp.so symbol table) as a last-resort fallback if the ELF table
// cannot be parsed on this device.
struct ApiEntry { const char* name; uint64_t rva; };
static const ApiEntry kApiTable[] = {
    { "il2cpp_domain_get",                0x1F55C88 },
    { "il2cpp_domain_get_assemblies",     0x1F55C94 },
    { "il2cpp_assembly_get_image",        0x1F5578C },
    { "il2cpp_image_get_name",            0x1F56360 },
    { "il2cpp_class_from_name",           0x1F557C4 },
    { "il2cpp_class_get_field_from_name", 0x1F557E4 },
    { "il2cpp_class_get_method_from_name",0x1F557EC },
    { "il2cpp_field_static_get_value",    0x1F55E7C },
    { "il2cpp_field_static_set_value",    0x1F55E80 },
    { "il2cpp_string_new",                0x1F560C8 },
    { "il2cpp_string_new_len",            0x1F560D4 },
    { "il2cpp_runtime_invoke",            0x1F560AC },
    { "il2cpp_thread_attach",             0x1F560E4 },
    { "il2cpp_value_box",                 0x1F56088 },
    { "il2cpp_class_get_type",            0x1F5586C },
    { "il2cpp_object_new",                0x1F56064 },
    { "il2cpp_free",                      0x1F55768 },
    { "il2cpp_class_get_name",            0x1F557F0 },
};

static void* resolve_sym(const char* sym) {
    if (g_il2cpp_handle) {
        void* p = dlsym(g_il2cpp_handle, sym);
        if (p) return p;
    }
    // fallback 1: global scope (in case the game loaded it RTLD_GLOBAL)
    void* p = dlsym(RTLD_DEFAULT, sym);
    if (p) return p;
    // fallback 2: in-memory ELF symbol table (works for APK-embedded libs)
    p = elf_lookup(sym);
    if (p) return p;
    // fallback 3: hard-coded export RVA + module base
    if (g_il2cpp_base) {
        for (const ApiEntry& e : kApiTable) {
            if (strcmp(e.name, sym) == 0) {
                LOGI("il2cpp: %s resolved via RVA table", sym);
                return (void*)(g_il2cpp_base + e.rva);
            }
        }
    }
    return nullptr;
}

#define RESOLVE(field, sym) do { \
    il2cpp.field = (decltype(il2cpp.field))resolve_sym(sym); \
    if (!il2cpp.field) { LOGE("il2cpp: missing symbol %s", sym); ok = false; } \
} while (0)

bool il2cpp_resolve() {
    static bool done = false, ok = false;
    if (done) return ok;

    if (!g_il2cpp_handle) {
        g_il2cpp_handle = open_il2cpp_handle();
        if (!g_il2cpp_handle) {
            // Injected build: the app's libs may be mapped from a split APK and
            // unreachable through dlopen(). Keep going with the in-memory ELF
            // symbol table instead of giving up.
            init_elf_lookup();
            if (!g_elf_symtab) {
                LOGI("il2cpp: libil2cpp.so not yet loadable");
                return false;
            }
            LOGI("il2cpp: dlopen unavailable, using in-memory ELF symbols");
        }
    }

    done = true;
    ok = true;
    RESOLVE(domain_get, "il2cpp_domain_get");
    RESOLVE(domain_get_assemblies, "il2cpp_domain_get_assemblies");
    RESOLVE(assembly_get_image, "il2cpp_assembly_get_image");
    RESOLVE(image_get_name, "il2cpp_image_get_name");
    RESOLVE(class_from_name, "il2cpp_class_from_name");
    RESOLVE(class_get_field_from_name, "il2cpp_class_get_field_from_name");
    RESOLVE(class_get_method_from_name, "il2cpp_class_get_method_from_name");
    RESOLVE(field_static_get_value, "il2cpp_field_static_get_value");
    RESOLVE(field_static_set_value, "il2cpp_field_static_set_value");
    RESOLVE(string_new, "il2cpp_string_new");
    RESOLVE(string_new_len, "il2cpp_string_new_len");
    RESOLVE(runtime_invoke, "il2cpp_runtime_invoke");
    RESOLVE(thread_attach, "il2cpp_thread_attach");
    RESOLVE(value_box, "il2cpp_value_box");
    RESOLVE(class_get_type, "il2cpp_class_get_type");
    RESOLVE(object_new, "il2cpp_object_new");
    RESOLVE(free, "il2cpp_free");
    RESOLVE(class_get_name, "il2cpp_class_get_name");
    if (ok) {
        LOGI("il2cpp: API resolved via %s", g_il2cpp_handle ? "handle" : "ELF table");
    } else {
        LOGI("il2cpp: some symbols missing, retrying later");
        done = false; // allow retry
    }
    return ok;
}

Il2CppClass* il2cpp_find_class(const char* assembly_name, const char* ns, const char* name) {
    if (!il2cpp_resolve()) return nullptr;
    Il2CppDomain* domain = il2cpp.domain_get();
    if (!domain) return nullptr;
    size_t count = 0;
    const Il2CppAssembly** asms = il2cpp.domain_get_assemblies(domain, &count);
    if (!asms) return nullptr;
    for (size_t i = 0; i < count; i++) {
        const Il2CppImage* img = il2cpp.assembly_get_image(asms[i]);
        if (!img) continue;
        const char* n = il2cpp.image_get_name(img);
        if (n && strcmp(n, assembly_name) == 0) {
            Il2CppClass* k = il2cpp.class_from_name(img, ns, name);
            if (k) return k;
        }
    }
    // fallback: search all images (some Unity versions name assemblies differently)
    for (size_t i = 0; i < count; i++) {
        const Il2CppImage* img = il2cpp.assembly_get_image(asms[i]);
        if (!img) continue;
        Il2CppClass* k = il2cpp.class_from_name(img, ns, name);
        if (k) return k;
    }
    return nullptr;
}

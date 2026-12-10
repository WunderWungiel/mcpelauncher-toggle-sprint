#include "got_hook.h"

#include <elf.h>
#include <link.h>
#include <sys/mman.h>
#include <unistd.h>

#include <cstdint>
#include <cstring>

namespace ts {
namespace {
struct Search {
  const char* suffix;
  ElfW(Addr) base = 0;
  const ElfW(Phdr)* phdr = nullptr;
  ElfW(Half) phnum = 0;
};

bool endsWith(const char* s, const char* suffix) {
  if (!s) return false;
  size_t n = std::strlen(s), m = std::strlen(suffix);
  return n >= m && std::strcmp(s + n - m, suffix) == 0;
}

int findLib(struct dl_phdr_info* info, size_t, void* data) {
  auto* s = static_cast<Search*>(data);
  if (!endsWith(info->dlpi_name, s->suffix)) return 0;
  s->base = info->dlpi_addr;
  s->phdr = info->dlpi_phdr;
  s->phnum = info->dlpi_phnum;
  return 1;
}

// .dynamic pointers are link-time addresses in bionic-style linkers but may be
// relocated in place by others; the library is linked at 0, so a value below
// the load base is still unrelocated.
template <class T> T* dynPtr(ElfW(Addr) base, ElfW(Addr) v) {
  return reinterpret_cast<T*>(v < base ? v + base : v);
}

bool patchRelocs(ElfW(Addr) base, const ElfW(Rela)* rel, size_t bytes,
                 const ElfW(Sym)* symtab, const char* strtab, const char* symbol,
                 void* replacement, void** original) {
  for (size_t i = 0; i < bytes / sizeof(ElfW(Rela)); i++) {
    unsigned type = ELF64_R_TYPE(rel[i].r_info);
    if (type != R_X86_64_JUMP_SLOT && type != R_X86_64_GLOB_DAT) continue;
    const ElfW(Sym)& sym = symtab[ELF64_R_SYM(rel[i].r_info)];
    if (std::strcmp(strtab + sym.st_name, symbol) != 0) continue;
    void** slot = reinterpret_cast<void**>(base + rel[i].r_offset);
    long page = sysconf(_SC_PAGESIZE);
    void* pageStart = reinterpret_cast<void*>(reinterpret_cast<uintptr_t>(slot) &
                                              ~static_cast<uintptr_t>(page - 1));
    if (mprotect(pageStart, page, PROT_READ | PROT_WRITE) != 0) return false;
    if (*slot != replacement) {
      *original = *slot;
      *slot = replacement;
    }
    return true;
  }
  return false;
}
}  // namespace

bool hookImport(const char* libSuffix, const char* symbol, void* replacement,
                void** original) {
  Search s{libSuffix};
  if (!dl_iterate_phdr(findLib, &s) || !s.phdr) return false;
  const ElfW(Dyn)* dyn = nullptr;
  for (ElfW(Half) i = 0; i < s.phnum; i++)
    if (s.phdr[i].p_type == PT_DYNAMIC)
      dyn = reinterpret_cast<const ElfW(Dyn)*>(s.base + s.phdr[i].p_vaddr);
  if (!dyn) return false;
  const ElfW(Sym)* symtab = nullptr;
  const char* strtab = nullptr;
  const ElfW(Rela)* jmprel = nullptr;
  const ElfW(Rela)* rela = nullptr;
  size_t jmprelSz = 0, relaSz = 0;
  for (; dyn->d_tag != DT_NULL; dyn++) {
    switch (dyn->d_tag) {
      case DT_SYMTAB: symtab = dynPtr<const ElfW(Sym)>(s.base, dyn->d_un.d_ptr); break;
      case DT_STRTAB: strtab = dynPtr<const char>(s.base, dyn->d_un.d_ptr); break;
      case DT_JMPREL: jmprel = dynPtr<const ElfW(Rela)>(s.base, dyn->d_un.d_ptr); break;
      case DT_PLTRELSZ: jmprelSz = dyn->d_un.d_val; break;
      case DT_RELA: rela = dynPtr<const ElfW(Rela)>(s.base, dyn->d_un.d_ptr); break;
      case DT_RELASZ: relaSz = dyn->d_un.d_val; break;
    }
  }
  if (!symtab || !strtab) return false;
  if (jmprel && patchRelocs(s.base, jmprel, jmprelSz, symtab, strtab, symbol,
                            replacement, original))
    return true;
  return rela && patchRelocs(s.base, rela, relaSz, symtab, strtab, symbol,
                             replacement, original);
}
}  // namespace ts

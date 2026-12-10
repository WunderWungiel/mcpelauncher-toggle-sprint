#pragma once
namespace ts {
// Redirects calls that the library whose path ends in `libSuffix` makes to the
// imported function `symbol` (via its PLT/GOT) to `replacement`. Stores the
// previous target in *original. Returns false if the import isn't found.
bool hookImport(const char* libSuffix, const char* symbol, void* replacement,
                void** original);
}  // namespace ts

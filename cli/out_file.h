// out_file.h -- writing an output file for the command-line tools (asmc, asmsim, asmdis, asmhw, asmblk).
// A missing folder on the way to the file is made first (all levels, like mkdir -p); when the file still
// cannot be written, the tool says which file and why on stderr, and the caller returns exit code 2.
#pragma once
#include <cerrno>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <system_error>

namespace asmcli {

// Writes n bytes to p; on failure prints "<tool>: cannot write <p>: <reason>" and returns false.
inline bool writeOutFile(const char* tool, const std::filesystem::path& p, const void* data, size_t n) {
    namespace fs = std::filesystem;
    std::error_code ec;
    const fs::path parent = p.parent_path();
    if (!parent.empty() && !fs::is_directory(parent, ec)) {
        ec.clear();
        fs::create_directories(parent, ec);
        if (ec || !fs::is_directory(parent)) {
            std::fprintf(stderr, "%s: cannot write %s: cannot make the folder %s: %s\n", tool, p.string().c_str(), parent.string().c_str(),
                         ec ? ec.message().c_str() : "a file of that name is in the way");
            return false;
        }
    }
    errno = 0;
    std::ofstream o(p, std::ios::binary);
    if (!o) {
        const int e = errno;
        std::fprintf(stderr, "%s: cannot write %s: %s\n", tool, p.string().c_str(),
                     e ? std::generic_category().message(e).c_str() : "the file cannot be opened for writing");
        return false;
    }
    o.write(static_cast<const char*>(data), static_cast<std::streamsize>(n));
    o.close();
    if (!o) {
        std::fprintf(stderr, "%s: cannot write %s: writing failed (disk full?)\n", tool, p.string().c_str());
        return false;
    }
    return true;
}
inline bool writeOutText(const char* tool, const std::filesystem::path& p, const std::string& s) { return writeOutFile(tool, p, s.data(), s.size()); }

}  // namespace asmcli

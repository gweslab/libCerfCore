#include <cerfcore/platform/host_file.h>

#include <cerfcore/platform/host_error.h>
#include <cerfcore/platform/host_process.h>

#include <algorithm>

namespace cerfcore {

namespace host_platform {

namespace {

constexpr uint64_t kWritePieceBytes = 0x40000000u;

}

bool HostFile::WriteAll(const void* src, uint64_t length) {
    const auto* bytes = static_cast<const uint8_t*>(src);
    uint64_t    at    = 0;
    while (at < length) {
        const uint32_t piece = static_cast<uint32_t>(std::min(length - at, kWritePieceBytes));
        uint32_t done = 0;
        if (!Write(bytes + at, piece, done)) return false;
        at += done;
    }
    return true;
}

HostFileReplacement::HostFileReplacement(const std::string& path, TempNaming naming)
    : path_(path),
      temp_(naming == TempNaming::kPerProcess ? path + "." + std::to_string(CurrentProcessId()) + ".tmp"
                                              : path + ".tmp") {}

HostFileReplacement::~HostFileReplacement() {
    Abandon();
}

bool HostFileReplacement::RemoveStaleTemp(uint32_t& error) {
    error = 0;
    return DeleteHostFile(temp_, error) != DeleteResult::kFailed;
}

bool HostFileReplacement::Commit(bool write_through) {
    if (!ReplaceHostFile(temp_, path_, write_through)) return false;
    created_ = false;
    return true;
}

void HostFileReplacement::Abandon() {
    if (!created_) return;
    created_         = false;
    uint32_t ignored = 0;
    DeleteHostFile(temp_, ignored);
}

bool ReplaceHostFileContents(const std::string& path, std::string_view bytes, bool write_through,
                             uint32_t& error, TempNaming naming) {
    HostFileReplacement replacement(path, naming);
    HostFile            file;
    if (!file.Open(replacement.TempPath(), FileMode::kWriteNew)) {
        error = LastErrorCode();
        return false;
    }
    replacement.MarkCreated();
    bool written = file.WriteAll(bytes.data(), bytes.size());
    error        = written ? 0 : LastErrorCode();
    if (!file.Close() && written) {
        written = false;
        error   = LastErrorCode();
    }
    if (!written) return false;
    if (replacement.Commit(write_through)) return true;
    error = LastErrorCode();
    return false;
}

}

}

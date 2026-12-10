#pragma once

#include <cstdint>
#include <string>
#include <string_view>

namespace cerfcore {

namespace host_platform {

enum class FileMode : uint8_t {
    kReadExisting,
    kWriteNew,
    kWriteNewShared,
    kReadWriteAlways,
    kReadWriteExisting,
};

struct HostFileIdentity {
    uint64_t volume = 0;
    uint64_t file   = 0;
};

class HostFile {
public:
    HostFile() = default;
    ~HostFile();
    HostFile(const HostFile&)            = delete;
    HostFile& operator=(const HostFile&) = delete;

    bool Open(const std::string& path, FileMode mode);
    bool Close();
    bool IsOpen() const { return handle_ != nullptr; }

    bool Size(uint64_t& size) const;
    bool Identity(HostFileIdentity& identity) const;
    bool SeekTo(uint64_t offset);
    bool SeekToEnd();
    bool Read(void* dst, uint32_t length, uint32_t& done);
    bool Write(const void* src, uint32_t length, uint32_t& done);
    bool WriteAll(const void* src, uint64_t length);
    void MarkSparse();
    bool ZeroRange(uint64_t begin, uint64_t end);

private:
    void* handle_ = nullptr;
};

enum class TempNaming : uint8_t {
    kPerProcess,
    kSingleWriter,
};

class HostFileReplacement {
public:
    HostFileReplacement(const std::string& path, TempNaming naming);
    ~HostFileReplacement();
    HostFileReplacement(const HostFileReplacement&)            = delete;
    HostFileReplacement& operator=(const HostFileReplacement&) = delete;

    const std::string& Path() const { return path_; }
    const std::string& TempPath() const { return temp_; }
    bool               RemoveStaleTemp(uint32_t& error);
    void               MarkCreated() { created_ = true; }
    bool               Commit(bool write_through);
    void               Abandon();

private:
    std::string path_;
    std::string temp_;
    bool        created_ = false;
};

enum class DeleteResult : uint8_t {
    kDeleted,
    kMissing,
    kFailed,
};

DeleteResult DeleteHostFile(const std::string& path, uint32_t& error);
bool         ReplaceHostFile(const std::string& from, const std::string& to, bool write_through);
bool         ReplaceHostFileContents(const std::string& path, std::string_view bytes, bool write_through,
                                     uint32_t& error, TempNaming naming = TempNaming::kPerProcess);
bool         HostRegularFileSize(const std::string& path, uint64_t& size);
bool         HostFileExists(const std::string& path);
bool         HostPathExists(const std::string& path);

}

}

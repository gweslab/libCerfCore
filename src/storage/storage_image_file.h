#pragma once

#include <cerfcore/platform/host_file.h>

#include <cstdint>
#include <functional>
#include <string>

namespace cerfcore {

class StorageImageFile {
public:
    using UserErrorFn = std::function<void(const char* message)>;

    explicit StorageImageFile(UserErrorFn user_error);

    bool Open(std::string owner, const std::string& path, uint64_t size,
              host_platform::FileMode mode = host_platform::FileMode::kReadWriteAlways);
    void Bind(std::string owner, const std::string& path, uint8_t* image, uint32_t size,
              host_platform::FileMode mode = host_platform::FileMode::kReadWriteAlways);

    void ReadAt(uint64_t offset, uint8_t* dst, uint32_t length);
    void WriteAt(uint64_t offset, const uint8_t* src, uint32_t length);

    bool IsOpen() const { return file_.IsOpen(); }

private:
    void Refuse(const char* format, ...);

    UserErrorFn             user_error_;
    std::string             owner_;
    std::string             path_;
    host_platform::HostFile file_;
};

}

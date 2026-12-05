// SPDX-License-Identifier: MIT
// Arduino LittleFS on the app's LittleFS data partition (label "data" in common/partitions).
#pragma once

#include <stddef.h>

#include "FS.h"
#include "lgfx/v1/misc/DataWrapper.hpp"

#ifndef COMPAT_FS_BASE
#define COMPAT_FS_BASE "/littlefs"
#endif

namespace fs {

class LittleFSFS : public FS {
public:
    LittleFSFS() : FS(COMPAT_FS_BASE) {}
    // Arduino leaves an unformatted partition unmounted. EspHub installs no filesystem image,
    // so the first start formats the partition and the defaults come from the app.
    bool begin(bool formatOnFail = true);
    bool format(void);
    size_t totalBytes(void);
    size_t usedBytes(void);
};

}  // namespace fs

extern fs::LittleFSFS LittleFS;

// lcd.drawJpgFile(LittleFS, path, ...) reads through fs::File, as with Arduino-ESP32's FS.
namespace lgfx {
inline namespace v1 {
template <>
struct DataWrapperT<fs::LittleFSFS> : public DataWrapper {
    explicit DataWrapperT(fs::LittleFSFS *fs) : DataWrapper(), _fs(fs) {}
    bool open(const char *path) override
    {
        _file = _fs->open(path, FILE_READ);
        return _file;
    }
    int read(uint8_t *buf, uint32_t len) override { return (int)_file.read(buf, len); }
    void skip(int32_t offset) override { _file.seek(offset, fs::SeekCur); }
    bool seek(uint32_t offset) override { return _file.seek(offset, fs::SeekSet); }
    void close(void) override { _file.close(); }
    int32_t tell(void) override { return (int32_t)_file.position(); }

private:
    fs::LittleFSFS *_fs;
    fs::File _file;
};
}  // namespace v1
}  // namespace lgfx

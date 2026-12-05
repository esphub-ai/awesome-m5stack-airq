// SPDX-License-Identifier: MIT
// Arduino fs::FS and fs::File over ESP-IDF VFS. Files the sketch only reads (the screen images,
// the web page and the default settings from upstream data/) are built into the app, because
// EspHub installs only the app image; a file written to LittleFS takes precedence over them.
#pragma once

#include <stddef.h>
#include <stdint.h>

#include <memory>

#include "Arduino.h"

#define FILE_READ "r"
#define FILE_WRITE "w"

namespace fs {

enum SeekMode { SeekSet = 0, SeekCur = 1, SeekEnd = 2 };

struct FileImpl;

class File {
public:
    File() = default;
    explicit File(std::shared_ptr<FileImpl> impl) : _impl(std::move(impl)) {}
    operator bool() const;
    size_t write(uint8_t data) { return write(&data, 1); }
    size_t write(const uint8_t *data, size_t size);
    int available(void);
    int read(void);
    size_t read(uint8_t *buffer, size_t size);
    size_t readBytes(char *buffer, size_t length) { return read((uint8_t *)buffer, length); }
    bool seek(uint32_t pos, SeekMode mode = SeekSet);
    size_t position(void) const;
    size_t size(void) const;
    void close(void);
    const char *name(void) const;
    const char *path(void) const;
    bool isDirectory(void) const;
    File openNextFile(const char *mode = FILE_READ);

private:
    std::shared_ptr<FileImpl> _impl;
};

class FS {
public:
    explicit FS(const char *base_path) : _base(base_path) {}
    File open(const char *path, const char *mode = FILE_READ);
    bool exists(const char *path);

protected:
    const char *_base;
};

}  // namespace fs

using fs::File;
using fs::FS;

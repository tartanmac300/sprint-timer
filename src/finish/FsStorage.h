// Storage on the ESP32's flash (LittleFS). Writes go to a temporary file
// first and are then renamed, so a power cut can't leave a half-written file.
#pragma once
#include <LittleFS.h>

#include "Storage.h"

class FsStorage : public Storage {
 public:
  bool read(const char* path, std::string& out) override {
    File f = LittleFS.open(path, "r");
    if (!f) return false;
    out.clear();
    out.reserve(f.size());
    char buf[256];
    while (f.available()) {
      size_t n = f.read((uint8_t*)buf, sizeof(buf));
      if (n == 0) break;
      out.append(buf, n);
    }
    return true;
  }

  bool write(const char* path, const std::string& data) override {
    std::string tmp = std::string(path) + ".tmp";
    File f = LittleFS.open(tmp.c_str(), "w");
    if (!f) return false;
    bool ok = f.write((const uint8_t*)data.data(), data.size()) == data.size();
    f.close();
    if (!ok) return false;
    LittleFS.remove(path);
    return LittleFS.rename(tmp.c_str(), path);
  }

  bool append(const char* path, const std::string& data) override {
    File f = LittleFS.open(path, "a");
    if (!f) return false;
    return f.write((const uint8_t*)data.data(), data.size()) == data.size();
  }

  void remove(const char* path) override {
    if (LittleFS.exists(path)) LittleFS.remove(path);
  }
};

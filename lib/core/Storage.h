// Storage: the small file API the Brain needs. On the ESP32 this is LittleFS;
// in tests and the PC simulator it is plain files or memory.
#pragma once
#include <string>

class Storage {
 public:
  virtual ~Storage() {}
  virtual bool read(const char* path, std::string& out) = 0;
  virtual bool write(const char* path, const std::string& data) = 0;
  virtual bool append(const char* path, const std::string& data) = 0;
  virtual void remove(const char* path) = 0;
};

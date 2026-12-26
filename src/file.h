// File: a stdio file behind a virtual interface (vtable 0x4514cc), and
// PackFile: a file stored inside the data.bin archive (vtable 0x451eec).
#ifndef WF_FILE_H_
#define WF_FILE_H_

#include <stdio.h>

// VTABLE: WF 0x4514cc
class File {
 public:
  File() { file_ = NULL; }
  enum Mode { kRead, kWrite, kAppend, kReadUpdate };

  // scalar deleting dtor 0x401f40
  virtual ~File() {
    if (file_ != NULL) {
      fclose(file_);
    }
    file_ = NULL;
  }
  // FUNCTION: WF 0x401d90
  virtual int Open(const char* path, int mode) {
    file_ = fopen(path, modes_[mode]);
    return file_ != NULL;
  }
  virtual void Close();  // 0x401ac0
  virtual int IsOpen();  // 0x401cc0
  // FUNCTION: WF 0x401cd0
  virtual int Read(void* buffer, int size) {
    if (file_ != NULL) {
      return fread(buffer, 1, size, file_);
    }
    return 0;
  }
  virtual int Write(const void* buffer, int size);  // 0x401d00
  virtual void Flush();                             // 0x401d30
  // FUNCTION: WF 0x401d40
  virtual int Seek(long offset, int origin) {
    if (file_ != NULL) {
      return fseek(file_, offset, origin);
    }
    return 0;
  }
  virtual long Tell();  // 0x401d70
  virtual long Size();  // 0x401dc0

  FILE* handle() const { return file_; }
  // Reads exactly `size` bytes; returns 0 on a short read. 0x40ea30
  int ReadExact(void* buffer, int size) {
    if (file_ != NULL) {
      return Read(buffer, size) == size;
    }
    return 0;
  }
  // Writes exactly `size` bytes; returns 0 on a short write. 0x412fb0
  int WriteExact(const void* buffer, int size) {
    if (file_ != NULL) {
      return Write(buffer, size) == size;
    }
    return 0;
  }

 protected:
  FILE* file_;  // 0x04

 private:
  static const char* modes_[];  // 0x45d16c, fopen modes indexed by Mode
};

// VTABLE: WF 0x451eec
class PackFile : public File {
 public:
  PackFile() {
    file_ = NULL;
    pos_ = 0;
    size_ = 0;
  }
  // 0x40a1b0, scalar deleting dtor 0x40a290
  virtual ~PackFile() { Close(); }
  // Opens the archive member `name`; only File::kRead is supported.
  virtual int Open(const char* name, int mode);  // 0x40dbb0 (pack.cpp)
  // FUNCTION: WF 0x409b40
  virtual void Close() {
    if (file_ != NULL) {
      fclose(file_);
    }
    file_ = NULL;
    pos_ = 0;
    size_ = 0;
  }
  // FUNCTION: WF 0x409b70
  virtual int Read(void* buffer, int size) {
    if (file_ != NULL) {
      if (size > size_ - pos_) {
        size = size_ - pos_;
      }
      pos_ += size;
      return fread(buffer, 1, size, file_);
    }
    return 0;
  }
  // FUNCTION: WF 0x40a1f0
  virtual int Write(const void* buffer, int size) { return 0; }
  // 0x406900 (an empty function shared by many classes)
  virtual void Flush() {}
  // FUNCTION: WF 0x40a220
  virtual int Seek(long offset, int origin) {
    if (file_ != NULL) {
      switch (origin) {
        case SEEK_SET:
          pos_ = offset;
          break;
        case SEEK_CUR:
          pos_ = pos_ + offset;
          break;
        case SEEK_END:
          pos_ = size_ + offset;
          break;
        default:
          return -1;
      }
      if (pos_ > size_) {
        pos_ = size_;
      } else if (pos_ < 0) {
        pos_ = 0;
      }
      return fseek(file_, offset_ + pos_, SEEK_SET);
    }
    return -1;
  }
  // FUNCTION: WF 0x40a200
  virtual long Tell() { return pos_; }
  // FUNCTION: WF 0x40a210
  virtual long Size() { return size_; }

 private:
  long offset_;  // 0x08, start of the member in data.bin
  long pos_;     // 0x0c
  long size_;    // 0x10
};

// Loads the data.bin directory; returns 0 on failure.
int OpenPack(const char* path);  // 0x40dce0
// Frees the directory.
void ClosePack();  // 0x40dc80

// Functions annotated by symbol: compiler-generated destructors and inline,
// macro-made or ICF-folded functions, which have no line of their own.

// FUNCTION: WF 0x401c90
// ??1File@@UAE@XZ

// SYNTHETIC: WF 0x401f40
// File::`scalar deleting destructor'

// FUNCTION: WF 0x40a1b0
// ??1PackFile@@UAE@XZ

// SYNTHETIC: WF 0x40a290
// PackFile::`scalar deleting destructor'

// FUNCTION: WF 0x40ea30
// ?ReadExact@File@@QAEHPAXH@Z

// FUNCTION: WF 0x412fb0
// ?WriteExact@File@@QAEHPBXH@Z

#endif  // WF_FILE_H_

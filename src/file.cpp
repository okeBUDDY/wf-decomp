#include "file.h"

// GLOBAL: WF 0x45d16c
const char* File::modes_[] = {"rb", "wb", "ab", "rb+"};

// FUNCTION: WF 0x401ac0
void File::Close() {
  if (file_ != NULL) {
    fclose(file_);
  }
  file_ = NULL;
}

// FUNCTION: WF 0x401cc0
int File::IsOpen() { return file_ != NULL; }

// FUNCTION: WF 0x401d00
int File::Write(const void* buffer, int size) {
  if (file_ != NULL) {
    return fwrite(buffer, 1, size, file_);
  }
  return 0;
}

// FUNCTION: WF 0x401d30
void File::Flush() {
  if (file_ != NULL) {
    fflush(file_);
  }
}

// FUNCTION: WF 0x401d70
long File::Tell() {
  if (file_ != NULL) {
    return ftell(file_);
  }
  return 0;
}

// FUNCTION: WF 0x401dc0
long File::Size() {
  if (file_ != NULL) {
    long pos = Tell();
    Seek(0, SEEK_END);
    long size = Tell();
    Seek(pos, SEEK_SET);
    return size;
  }
  return 0;
}

#include "score_table.h"

#include <stdio.h>
#include <string.h>

#include "application.h"
#include "file.h"
#include "game.h"

// GLOBAL: WF 0x45de80
const char* kRankNames[ScoreTable::kEntries] = {"1ST", "2ND", "3RD", "4TH",
                                                "5TH", "6TH", "7TH", "8TH"};
// GLOBAL: WF 0x468d90
char g_text_buffer[256];

// FUNCTION: WF 0x420f60
ScoreTable::ScoreTable() {
  path_[0] = '\0';
  rank_ = -1;
}

// FUNCTION: WF 0x420f80
void ScoreTable::SetRules(const GameRules* rules) { rules_ = *rules; }

// FUNCTION: WF 0x420fa0
void ScoreTable::Reset() {
  ScoreEntry* entry = entries_;
  unsigned score = 80000;
  for (int i = 0; i < kEntries; ++i, score -= 10000, ++entry) {
    entry->score = score;
    entry->time = 0;
    entry->stage = 1;
    entry->deaths = 0;
    strcpy(entry->name, "---");
  }
  rank_ = -1;
}

// FUNCTION: WF 0x420fe0
int ScoreTable::FindRank(const ScoreEntry* entry) {
  int rank;
  for (rank = kEntries - 1; rank >= 0; --rank) {
    if (entry->score < entries_[rank].score) {
      break;
    }
  }
  ++rank;
  if (rank == kEntries) {
    return -1;
  }
  return rank;
}

// FUNCTION: WF 0x421010
void ScoreTable::Insert(const ScoreEntry* entry, int rank) {
  if (rank < 0) {
    // The search of FindRank(), written out (calling it changes the
    // register choice).
    for (rank = kEntries - 1; rank >= 0; --rank) {
      if (entry->score < entries_[rank].score) {
        break;
      }
    }
    ++rank;
    if (rank == kEntries) {
      rank = -1;
    }
  }
  if (rank >= 0) {
    for (int i = kEntries - 1; i > rank; --i) {
      entries_[i] = entries_[i - 1];
    }
    entries_[rank] = *entry;
  }
  rank_ = rank;
}

// FUNCTION: WF 0x4210c0
int ScoreTable::Format(char* text) {
  const ScoreEntry* entry = entries_;
  strcpy(text, "   NAME SCORE      STG DEAD TIME\n\n\n");
  char* line = text + strlen(text);
  for (int i = 0; i < kEntries; ++i, ++entry) {
    const char* begin;
    const char* end;
    if (i == rank_) {
      begin = "@@1";
      end = "@@0";
    } else {
      // STRING: WF 0x45182e
      end = "";
      begin = "";
    }
    sprintf(line, "%s%s %-3.3s %010d %3d %3d  %02d:%02d:%02d%s\n\n\n", begin,
            kRankNames[i], entry->name, entry->score, entry->stage,
            entry->deaths, entry->time / 3600, entry->time % 3600 / 60,
            entry->time % 60, end);
    line += strlen(line);
  }
  return strlen(text) - (rank_ >= 0 ? 6 : 0);
}

// FUNCTION: WF 0x4211e0
int ScoreTable::Save() {
  File file;
  if (!file.Open(path_, File::kWrite)) {
    return 0;
  }
  int version = kFileVersion;
  if (!file.WriteExact(&version, sizeof(version))) {
    return 0;
  }
  FileHeader header;
  header.count = 1;
  header.size = sizeof(rules_) + sizeof(entries_);
  if (!file.WriteExact(&header, sizeof(header))) {
    return 0;
  }
  if (!file.WriteExact(&rules_, sizeof(rules_))) {
    return 0;
  }
  if (!file.WriteExact(entries_, sizeof(entries_))) {
    return 0;
  }
  return 1;
}

// FUNCTION: WF 0x421330
void ScoreTable::Recover() {
  MessageBox(g_application.window, "Score data was broken.", "WARNING",
             MB_ICONWARNING);
  Reset();
  Save();
}

// FUNCTION: WF 0x421360
int ScoreTable::Load() {
  File file;
  if (path_[0] == '\0' || !file.Open(path_, File::kRead)) {
    return 0;
  }
  int version;
  if (!file.ReadExact(&version, sizeof(version))) {
    Recover();
    return 0;
  }
  FileHeader header;
  if (version != kFileVersion) {
    Recover();
    return 0;
  }
  if (!file.ReadExact(&header, sizeof(header))) {
    Recover();
    return 0;
  }
  long pos = file.Tell();
  for (int i = 0; i < header.count; ++i, pos += header.size) {
    file.Seek(pos, SEEK_SET);
    GameRules rules;
    if (!file.ReadExact(&rules, sizeof(rules))) {
      Recover();
      return 0;
    }
    if (memcmp(&rules_, &rules, sizeof(rules)) == 0) {
      if (!file.ReadExact(entries_, sizeof(entries_))) {
        Recover();
        return 0;
      }
      return 1;
    }
  }
  return 0;
}

// FUNCTION: WF 0x421540
int ScoreTable::Store() {
  File file;
  if (path_[0] == '\0' || !file.Open(path_, File::kReadUpdate)) {
    return 0;
  }
  file.Seek(0, SEEK_SET);
  int version;
  if (!file.ReadExact(&version, sizeof(version))) {
    return 0;
  }
  if (version != kFileVersion) {
    return 0;
  }
  FileHeader header;
  if (!file.ReadExact(&header, sizeof(header))) {
    return 0;
  }
  long pos = file.Tell();
  int i;
  for (i = 0; i < header.count; ++i, pos += header.size) {
    file.Seek(pos, SEEK_SET);
    GameRules rules;
    if (!file.ReadExact(&rules, sizeof(rules))) {
      return 0;
    }
    if (memcmp(&rules_, &rules, sizeof(rules)) == 0) {
      break;
    }
  }
  file.Seek(pos, SEEK_SET);
  if (!file.WriteExact(&rules_, sizeof(rules_))) {
    return 0;
  }
  if (!file.WriteExact(entries_, sizeof(entries_))) {
    return 0;
  }
  if (i == header.count) {
    ++header.count;
    file.Seek(sizeof(version), SEEK_SET);
    if (!file.WriteExact(&header, sizeof(header))) {
      return 0;
    }
  }
  return 1;
}

// FUNCTION: WF 0x4217b0
void ScoreTable::Import() {
  File file;
  if (!file.Open(path_, File::kRead)) {
    g_application.profile.SetSection("Score");
    ScoreEntry* entry = entries_;
    for (int i = 0; i < kEntries; ++i, ++entry) {
      char key[8];
      sprintf(key, "%d", i + 1);
      g_application.profile.GetString(key, "", g_text_buffer,
                                      sizeof(g_text_buffer));
      if (g_text_buffer[0] == '\0') {
        Reset();
        break;
      }
      sscanf(g_text_buffer, "%d %hd %hd", &entry->score, &entry->stage,
             &entry->deaths);
      sprintf(key, "%dname", i + 1);
      g_application.profile.GetString(key, "---", entry->name,
                                      sizeof(entry->name));
      entry->time = 0;
    }
    if (!Save()) {
      path_[0] = '\0';
    }
  }
}

// FUNCTION: WF 0x421990
void ScoreTable::Init(const char* path) {
  g_game.GetDefaultRules(&rules_);
  strcpy(path_, path);
  Import();
  Reset();
}

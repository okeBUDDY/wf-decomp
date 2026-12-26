// The title of the planned boss.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "enm_param.h"
#include "fonts.h"

// FUNCTION: WF 0x417c10
void CEnmParam::ChooseTitle() {
  EnmTitle title;
  memset(&title, 0xff, sizeof(title));
  if (state_.sides[0].mode == 0 && state_.sides[1].mode == 0) {
    title.words[0] = 0;
  } else if (state_.sides[0].mode == 3 || state_.sides[1].mode == 3) {
    title.words[0] = state_.title.words[0];
    if (state_.sides[0].mode == 4) {
      if (state_.sides[1].progress >= 100) {
        title.words[0] = 0x17;
      }
    } else if (state_.sides[1].mode == 4) {
      if (state_.sides[0].progress >= 100) {
        title.words[0] = 0x18;
      }
    } else if (state_.sides[0].progress >= 100 &&
               state_.sides[1].progress >= 100) {
      title.words[0] = 0x19;
    }
  } else if (state_.sides[0].progress >= 100 &&
             state_.sides[1].progress >= 100) {
    switch (state_.sides[0].mode) {
      case 1:
        switch (state_.sides[1].mode) {
          case 1:
            title.words[0] = 0xe;
            break;
          case 2:
            title.words[0] = 0xf;
            break;
          case 4:
            title.words[0] = 0x10;
            break;
        }
        break;
      case 2:
        switch (state_.sides[1].mode) {
          case 1:
            title.words[0] = 0x11;
            break;
          case 2:
            title.words[0] = 0x12;
            break;
          case 4:
            title.words[0] = 0x13;
            break;
        }
        break;
      case 4:
        switch (state_.sides[1].mode) {
          case 1:
            title.words[0] = 0x14;
            break;
          case 2:
            title.words[0] = 0x15;
            break;
          case 4:
            title.words[0] = 0x16;
            break;
        }
        break;
    }
  } else {
    if (state_.sides[0].progress >= 0x41) {
      switch (state_.sides[0].mode) {
        case 1:
          title.words[1] = 0xb;
          break;
        case 2:
          title.words[1] = 0xc;
          break;
        case 4:
          title.words[1] = 0xd;
          break;
      }
    } else if (state_.sides[0].mode != 0) {
      switch (state_.sides[0].mode) {
        case 1:
          title.words[1] = 4;
          break;
        case 2:
          title.words[1] = 5;
          break;
        case 4:
          title.words[1] = 6;
          break;
      }
    }
    if (state_.sides[1].progress >= 0x41) {
      switch (state_.sides[1].mode) {
        case 1:
          title.words[0] = 8;
          break;
        case 2:
          title.words[0] = 9;
          break;
        case 4:
          title.words[0] = 0xa;
          break;
      }
    } else if (state_.sides[1].mode != 0) {
      if (state_.sides[0].mode == 0) {
        switch (state_.sides[1].mode) {
          case 1:
            title.words[0] = 4;
            break;
          case 2:
            title.words[0] = 5;
            break;
          case 4:
            title.words[0] = 6;
            break;
        }
      } else if (state_.sides[1].mode == state_.sides[0].mode &&
                 state_.sides[0].progress < 0x41) {
        title.words[0] = 7;
      } else {
        switch (state_.sides[1].mode) {
          case 1:
            title.words[0] = 1;
            break;
          case 2:
            title.words[0] = 2;
            break;
          case 4:
            title.words[0] = 3;
            break;
        }
      }
    }
  }

  EnmTitle* seen = titles_;
  int count = title_count_;
  int i;
  for (i = 0; i < title_count_; ++i, ++seen) {
    if (seen->words[0] == title.words[0] && seen->words[1] == title.words[1]) {
      break;
    }
  }
  if (i != count) {
    if (new_weapon_ >= 0 && weapon_parts_[new_weapon_] != 0) {
      title.weapon = new_weapon_;
      title.level = weapon_parts_[new_weapon_] * 2;
    } else {
      int most = -1;
      int main;
      int kinds = 0;
      int j;
      for (j = 0; j < 7; ++j) {
        if (weapon_parts_[j] > 0) {
          if (weapon_parts_[j] > most) {
            most = weapon_parts_[j];
            main = j;
          }
          ++kinds;
        }
      }
      for (j = 0; j < 7; ++j) {
        if (j != main && most - weapon_parts_[j] < 3) {
          break;
        }
      }
      if (j == 7) {
        title.weapon = main;
        title.level = most * 2;
      } else {
        title.weapon = 7;
        title.level = kinds;
      }
    }
    if (title.level > 20) {
      title.level = 20;
    }
    seen = titles_;
    for (i = 0; i < title_count_; ++i, ++seen) {
      if (seen->words[0] == title.words[0] &&
          seen->words[1] == title.words[1] && seen->weapon == title.weapon &&
          seen->level == title.level) {
        break;
      }
    }
  }
  if (i == count) {
    if (count >= 32) {
      title.variant = 20;
    } else {
      titles_[count] = title;
      ++title_count_;
    }
  } else {
    if (seen->variant >= 0) {
      if (++seen->variant >= 20) {
        seen->variant = 0;
      }
    } else {
      seen->variant = rand() % 20;
    }
    title.variant = seen->variant;
  }
  state_.title = title;
}

// A word of a title (8 bytes).
struct EnmTitleWord {
  const char* text;
  int alone;  // the word makes the title on its own, before the weapon
};

// The words of the titles, in Japanese (katakana).
extern EnmTitleWord g_title_words_ja[];   // 0x45d5e0
extern const char* g_weapon_words_ja[];   // 0x45d6b0
extern const char* g_level_words_ja[];    // 0x45d6d0, by weapon level
extern const char* g_variant_words_ja[];  // 0x45d728

// "The" in front of `word`: "ジ" before a vowel (ァ to ェ), else "ザ".
static inline const char* TheJa(const char* word) {
  if (static_cast<unsigned char>(word[0]) == 0x83 &&
      static_cast<unsigned char>(word[1]) >= 0x40 &&
      static_cast<unsigned char>(word[1]) <= 0x49) {
    return "ジ";
  }
  return "ザ";
}

// FUNCTION: WF 0x418030
void CEnmParam::FormatTitleJa(char* out) {
  char name[64] = "", weapon[64] = "";
  if (state_.title.words[0] >= 0) {
    strcat(name, g_title_words_ja[state_.title.words[0]].text);
  }
  if (state_.title.words[1] >= 0) {
    strcat(name, g_title_words_ja[state_.title.words[1]].text);
  }
  short level = state_.title.level;
  if (level >= 0) {
    strcat(weapon, g_level_words_ja[level]);
  }
  short kind = state_.title.weapon;
  if (kind >= 0) {
    strcat(weapon, g_weapon_words_ja[kind]);
  }
  int length;
  if (level < 0) {
    sprintf(out, "%s　%s", TheJa(name), name);
    length = strlen(name) + 4;
  } else if (g_title_words_ja[state_.title.words[0]].alone) {
    length = strlen(name) + strlen(weapon) + 6;
    if (length > 30) {
      sprintf(out, "%s　%s\n%s", name, TheJa(weapon), weapon);
      length = strlen(weapon);
    } else {
      sprintf(out, "%s　%s　%s", name, TheJa(weapon), weapon);
    }
  } else {
    const char* of = kind == 7 ? "ド" : "";
    length = strlen(weapon) + strlen(of) + strlen(name);
    if (length > 30) {
      sprintf(out, "%s%s\n%s", weapon, of, name);
      length = strlen(name);
    } else {
      sprintf(out, "%s%s%s", weapon, of, name);
    }
  }
  if (state_.title.variant >= 0) {
    const char* variant = g_variant_words_ja[state_.title.variant];
    if (strlen(variant) + length + 2 > 30) {
      strcat(out, "\n");
    } else {
      strcat(out, "　");
    }
    strcat(out, variant);
  }
}

// The words of the titles, in English.
extern EnmTitleWord g_title_words_en[];   // 0x45d780
extern const char* g_weapon_words_en[];   // 0x45d850
extern const char* g_level_words_en[];    // 0x45d870
extern const char* g_variant_words_en[];  // 0x45d8c8

// FUNCTION: WF 0x418400
void CEnmParam::FormatTitleEn(char* out) {
  char name[64] = "", weapon[64] = "";
  char first = state_.title.words[0];
  if (first >= 0) {
    strcat(name, g_title_words_en[first].text);
  }
  if (state_.title.words[1] >= 0) {
    strcat(name, g_title_words_en[state_.title.words[1]].text);
  }
  short level = state_.title.level;
  if (level >= 0) {
    strcat(weapon, g_level_words_en[level]);
  }
  if (state_.title.weapon >= 0) {
    strcat(weapon, g_weapon_words_en[state_.title.weapon]);
  }
  SIZE size;
  if (level < 0) {
    sprintf(out, "THE %s", name);
  } else if (g_title_words_en[first].alone) {
    sprintf(out, "%s WITH %sS", name, weapon);
    g_fonts.title.Measure(&size, out);
    if (size.cx >= 240) {
      out[strlen(name)] = '\n';
    }
  } else {
    sprintf(out, "%s%s %s", weapon,
            weapon[strlen(weapon) - 1] == 'E' ? "D" : "ED", name);
    g_fonts.title.Measure(&size, out);
    if (size.cx >= 240) {
      out[strlen(out) - strlen(name) - 1] = '\n';
    }
  }
  if (state_.title.variant >= 0) {
    const char* variant = g_variant_words_en[state_.title.variant];
    strcat(out, variant);
    g_fonts.title.Measure(&size, out);
    if (size.cx >= 240) {
      out[strlen(out) - strlen(variant)] = '\n';
    }
  }
}

// The words of the titles. They come after the functions: with their
// initializers in view, VC builds FormatTitleJa and FormatTitleEn
// differently.
// GLOBAL: WF 0x45d5e0
EnmTitleWord g_title_words_ja[26] = {
    {"ピュアハート", 0},   {"アタック", 0},       {"ワイド", 0},
    {"アーマード", 0},     {"アタッカー", 0},     {"ワイダー", 0},
    {"アーマー", 0},       {"ダブル", 0},         {"バスタード", 0},
    {"ウイング", 0},       {"トルネード", 0},     {"ストライカー", 0},
    {"アームズ", 0},       {"ディフェンダー", 0}, {"ムラマサ", 1},
    {"フェニックス", 0},   {"バーサーカー", 0},   {"スコルピオン", 0},
    {"アスラ", 1},         {"ヘカトンケイル", 0}, {"ビッグマグナム", 0},
    {"ハンマーヘッド", 0}, {"イセワン", 1},       {"カタストロフィ", 1},
    {"アルマゲドン", 1},   {"インフィニティ", 1},
};

// GLOBAL: WF 0x45d6b0
const char* g_weapon_words_ja[8] = {
    "バルカン",   "キャノン", "ビーム",   "ポッド",
    "スマッシュ", "ボマー",   "ニードル", "フォース",
};

// GLOBAL: WF 0x45d6d0
const char* g_level_words_ja[22] = {
    "",       "",       "ツイン", "トライ", "テトラ", "ペンタ",
    "ヘキサ", "セヴン", "オクタ", "ナイン", "デカ",   "ウンデカ",
    "ドデカ", "",       "ヘクト", "",       "メガ",   "",
    "ギガ",   "",       "テラ",   NULL,
};

// GLOBAL: WF 0x45d728
const char* g_variant_words_ja[22] = {
    "カスタム",   "ツヴァイ",     "オメガ",       "グレート",     "スーパー",
    "マキシマム", "パーフェクト", "フルサイズ",   "デス",         "エックス",
    "ファイナル", "リターンズ",   "ヘル",         "ファンタジー", "エキサイト",
    "クレイジー", "ブラボー",     "エクセレント", "スペシャル",   "ゴンザレス",
    "エターナル", NULL,
};

// GLOBAL: WF 0x45d780
EnmTitleWord g_title_words_en[26] = {
    {"PURE HEART", 0}, {"ATTACK ", 0},     {"WIDE ", 0},    {"ARMORED ", 0},
    {"ATTACKER", 0},   {"WIDER", 0},       {"ARMOR", 0},    {"DOUBLE ", 0},
    {"BUSTERD ", 0},   {"WING ", 0},       {"TORNADO ", 0}, {"STRIKER", 0},
    {"ARMS", 0},       {"DEFENDER", 0},    {"MURAMASA", 1}, {"PHOENIX", 0},
    {"BERSERKER", 0},  {"SCORPION", 0},    {"ASURA", 1},    {"HEKATONCHEIR", 0},
    {"BIG MAGNUM", 0}, {"HAMMER HEAD", 0}, {"ISE-ONE", 1},  {"CATASTROPHE", 1},
    {"ARMAGEDDON", 1}, {"INFINITY", 1},
};

// GLOBAL: WF 0x45d850
const char* g_weapon_words_en[8] = {
    "VULCAN", "CANNON", "BEAM", "POD", "SMASH", "BOMBER", "NEEDLE", "FORCE",
};

// GLOBAL: WF 0x45d870
const char* g_level_words_en[22] = {
    "",        "",       "TWIN-",  "TRI-",  "TETRA-", "PENTA-",
    "HEXA-",   "SEVEN-", "OCTA-",  "NINE-", "DECA-",  "UNDECA-",
    "DODECA-", "",       "HECTO-", "",      "MEGA-",  "",
    "GIGA-",   "",       "TERA-",  NULL,
};

// GLOBAL: WF 0x45d8c8
const char* g_variant_words_en[21] = {
    " CUSTOM",  " ZWEI",      " OMEGA",   " GREAT", " SUPER", " MAXIMUM",
    " PERFECT", " FULL SIZE", " DEATH",   " X",     " FINAL", " RETURNS",
    " HELL",    " FANTASY",   " EXCITE",  " CRAZY", " BRAVO", " EXCELLENT",
    " SPECIAL", " GONZALEZ",  " ETERNAL",
};

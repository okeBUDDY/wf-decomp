// The weapons of the cores (controls 40..49) and what they fire.
#include "actor_control.h"

#include <stdlib.h>
#include <string.h>

#include "actor.h"
#include "actor_system.h"
#include "application.h"
#include "enm_param.h"
#include "game.h"
#include "game_data.h"
#include "hl_3d.h"
#include "hls_anm.h"
#include "snd_sys.h"
#include "sounds.h"

// GLOBAL: WF 0x469130
ActorDesc BulletCoreControl::desc_;
// GLOBAL: WF 0x469164
ActorDesc ShellCoreControl::desc_;
// GLOBAL: WF 0x469198
ActorDesc LaserControl::glow_desc_;
// GLOBAL: WF 0x4691cc
ActorDesc LaserControl::beam_desc_;
// GLOBAL: WF 0x469200
int LaserControl::sound_users_[2];
// GLOBAL: WF 0x469208
ActorDesc SparkCoreControl::desc_;
// GLOBAL: WF 0x46923c
ActorDesc StreamCoreControl::desc_;

// FUNCTION: WF 0x413c30
int MissileControl::OnMove(Actor* actor) {
  if (actor->speed <= 0.0f) {
    return 0;
  }
  return 1;
}

struct LaserCoreWork;

// Actor::work of control 43, the laser of control 42.
struct LaserWork {
  LaserCoreWork* owner;  // 0x30
  float scale;           // 0x34, of the glow
  Actor* glow;           // 0x38, at the muzzle
  Actor* head;           // 0x3c, the first segment of the beam
  short timer;           // 0x40, frames until it ends (0: none)
  short sound;           // 0x42, 0/1: holds channel 19/20, 2: fading out
};

// FUNCTION: WF 0x414430
void LaserControl::OnDestroy(Actor* actor) {
  switch (reinterpret_cast<LaserWork*>(actor->work)->sound) {
    case 0:
      if (--sound_users_[0] == 0) {
        g_application.sound->channel(19)->Stop();
      }
      break;
    case 1:
      if (--sound_users_[1] == 0) {
        g_application.sound->channel(20)->Stop();
      }
      break;
  }
}

// Core controls -------------------------------------------------------------

// Actor::work of control 40.
struct BulletCoreWork : PartWork {
  short interval;             // 0x54, frames of firing
  unsigned short fire_angle;  // 0x56
  short delay;                // 0x58, until the next round
                              // 0x5a: padding
  float speed;                // 0x5c, of the bullets
};

// FUNCTION: WF 0x4139c0
void BulletCoreControl::Setup(Actor* actor, int rank) {
  BulletCoreWork* work = reinterpret_cast<BulletCoreWork*>(actor->work);
  short interval = rank / 10 * 4 + 4;
  work->interval = interval;
  work->speed = 4.0f;
  if (rank > 50) {
    work->speed = (rank - 50) * 0.0625f + 4.0f;
  }
  work->delay = 50 - rank * 30 / 100;
  work->volley_time = interval;
}

// FUNCTION: WF 0x413a40
int BulletCoreControl::Initialize() {
  memset(&desc_, 0, sizeof(desc_));
  desc_.color = 0xffffffff;
  HLSObject* sprite = g_pats.sys[0].Get(64);
  desc_.sprite = sprite;
  desc_.flags = Actor::kFaceStart;
  desc_.team = 9;
  desc_.hit_points = 1;
  desc_.speed = 6.0f;
  desc_.layer = 13;
  return 1;
}

// FUNCTION: WF 0x413aa0
int BulletCoreControl::OnCreate(Actor* actor, void* param) {
  InitCore(actor, param);
  actor->SetSprite(g_pats.sys[0].Get(48));
  actor->debris = kControlSmallExplosion;
  OnDamage(actor, kEventAim);
  return 1;
}

// FUNCTION: WF 0x413b00
int BulletCoreControl::OnMove(Actor* actor) {
  BulletCoreWork* work = reinterpret_cast<BulletCoreWork*>(actor->work);
  if (work->state != kEventFire) {
    return MovePart(actor);
  }
  short step = work->step;
  switch (step) {
    case 0:
      work->fire_angle = actor->ScreenAngle();
      work->timer = work->interval;
      work->step = ++step;
      // Fall through.
    case 1:
      if (!(work->timer & 3)) {
        desc_.x = actor->screen.m[2][0];
        desc_.y = actor->screen.m[2][1];
        desc_.start_angle = work->fire_angle;
        desc_.speed = work->speed;
        desc_.slot = work->slot;
        g_actor_system.Spawn(&desc_);
        g_application.sound->channel(17)->Assign(&g_sounds[kSndFireBl], 0,
                                                 1.0f);
      }
      if (--work->timer <= 0) {
        Schedule(actor, work->delay, kEventAim);
      }
      break;
  }
  return 1;
}

// Actor::work of control 47.
struct MissileCoreWork : PartWork {
  float speed;  // 0x54, of the missiles
  short delay;  // 0x58
};

// FUNCTION: WF 0x413be0
void MissileCoreControl::Setup(Actor* actor, int rank) {
  MissileCoreWork* work = reinterpret_cast<MissileCoreWork*>(actor->work);
  work->speed = rank * 0.05f + 5.0f;
  work->delay = 240 - rank * 150 / 100;
}

// FUNCTION: WF 0x413c60
int MissileCoreControl::OnCreate(Actor* actor, void* param) {
  InitCore(actor, param);
  actor->SetSprite(g_pats.sys[0].Get(53));
  actor->debris = kControlSmallExplosion;
  OnDamage(actor, kEventAim);
  return 1;
}

// FUNCTION: WF 0x413cc0
int MissileCoreControl::OnMove(Actor* actor) {
  MissileCoreWork* work = reinterpret_cast<MissileCoreWork*>(actor->work);
  if (work->state != kEventFire) {
    return MovePart(actor);
  }
  g_actor_system.Create(kControlMissile, NULL, actor->screen.m[2][0],
                        actor->screen.m[2][1], 11, actor->ScreenAngle(), work);
  g_application.sound->channel(22)->Assign(&g_sounds[kSndFireMs], 0, 1.0f);
  Schedule(actor, work->delay, kEventAim);
  return 1;
}

// Actor::work of control 48.
struct MissileWork {
  int unused[2];              // 0x30, not set: a missile carries no EnmSlot
                              // in work[0], unlike the bullets
  MissileCoreWork* launcher;  // 0x38
};

// FUNCTION: WF 0x413d50
int MissileControl::OnCreate(Actor* actor, void* param) {
  MissileWork* work = reinterpret_cast<MissileWork*>(actor->work);
  work->launcher = static_cast<MissileCoreWork*>(param);
  actor->team = 0x61;
  actor->debris = kControlLargeExplosion;
  actor->SetSprite(g_pats.sys[0].Get(67));
  actor->angle = actor->start_angle;
  actor->acceleration = -0.05f;
  actor->speed = work->launcher->speed;
  return 1;
}

// Actor::work of control 41.
struct ShellCoreWork : PartWork {
  short interval;  // 0x54
  short count;     // 0x56, shells in the fan
  short spread;    // 0x58, angle between two shells
                   // 0x5a: padding
  float speed;     // 0x5c
};

// FUNCTION: WF 0x413dc0
void ShellCoreControl::Setup(Actor* actor, int rank) {
  ShellCoreWork* work = reinterpret_cast<ShellCoreWork*>(actor->work);
  work->count = (rank >> 3) + 1;
  work->spread = 0x40;
  if (work->count * 0x40 > 0x400) {
    work->spread = 0x400 / work->count;
  }
  work->speed = rank * 0.025f + 3.0f;
  work->interval = 40 - rank * 20 / 100;
}

// FUNCTION: WF 0x413e30
int ShellCoreControl::Initialize() {
  memset(&desc_, 0, sizeof(desc_));
  desc_.color = 0xffffffff;
  HLSObject* sprite = g_pats.sys[0].Get(65);
  desc_.sprite = sprite;
  desc_.flags = 0;
  desc_.team = 9;
  desc_.hit_points = 1;
  desc_.speed = 4.0f;
  desc_.layer = 13;
  desc_.debris = 0;
  return 1;
}

// FUNCTION: WF 0x413ea0
int ShellCoreControl::OnCreate(Actor* actor, void* param) {
  InitCore(actor, param);
  actor->SetSprite(g_pats.sys[0].Get(49));
  actor->debris = kControlSmallExplosion;
  OnDamage(actor, kEventAim);
  return 1;
}

// FUNCTION: WF 0x413f00
int ShellCoreControl::OnMove(Actor* actor) {
  ShellCoreWork* work = reinterpret_cast<ShellCoreWork*>(actor->work);
  if (work->state != kEventFire) {
    return MovePart(actor);
  }
  desc_.x = actor->screen.m[2][0];
  desc_.y = actor->screen.m[2][1];
  desc_.speed = work->speed;
  desc_.slot = work->slot;
  int count = work->count;
  int angle = static_cast<short>(actor->ScreenAngle()) -
              ((count - 1) * work->spread >> 1);
  for (; count > 0; --count) {
    desc_.start_angle = angle;
    g_actor_system.Spawn(&desc_);
    angle += work->spread;
  }
  g_application.sound->channel(18)->Assign(&g_sounds[kSndFireCn], 0, 1.0f);
  Schedule(actor, work->interval, kEventAim);
  return 1;
}

// Actor::work of control 42.
struct LaserCoreWork : PartWork {
  Actor* laser;    // 0x54, control 43 while it fires
  short mode;      // 0x58, 0..2: the width of the beam
  short duration;  // 0x5a
  short delay;     // 0x5c
};

// FUNCTION: WF 0x413fc0
void LaserCoreControl::Setup(Actor* actor, int rank) {
  LaserCoreWork* work = reinterpret_cast<LaserCoreWork*>(actor->work);
  if (rank < 33) {
    work->mode = 0;
  } else {
    work->mode = (rank >= 66) + 1;
  }
  work->duration = (rank / 10 + 3) * 20;
  work->laser = NULL;
  work->delay = 180 - rank * 90 / 100;
  work->volley_time = work->duration + 10;
}

// FUNCTION: WF 0x414040
int LaserCoreControl::Initialize() {
  memset(&LaserControl::beam_desc_, 0, sizeof(LaserControl::beam_desc_));
  LaserControl::beam_desc_.color = 0xffffffff;
  LaserControl::beam_desc_.flags = Actor::kFaceStart | Actor::kAdditive;
  LaserControl::beam_desc_.team = 0x21;
  LaserControl::beam_desc_.hit_points = 1;
  LaserControl::beam_desc_.layer = 12;
  memset(&LaserControl::glow_desc_, 0, sizeof(LaserControl::glow_desc_));
  LaserControl::glow_desc_.color = 0xffffffff;
  HLSObject* sprite = g_pats.add[0].Get(16);
  LaserControl::glow_desc_.sprite = sprite;
  LaserControl::glow_desc_.flags = Actor::kAdditive;
  LaserControl::glow_desc_.team = 0;
  LaserControl::glow_desc_.hit_points = 1;
  LaserControl::glow_desc_.layer = 12;
  return 1;
}

// FUNCTION: WF 0x4140d0
int LaserCoreControl::OnCreate(Actor* actor, void* param) {
  InitCore(actor, param);
  actor->SetSprite(g_pats.sys[0].Get(50));
  actor->debris = kControlSmallExplosion;
  OnDamage(actor, kEventAim);
  return 1;
}

// FUNCTION: WF 0x414130
int LaserCoreControl::OnMove(Actor* actor) {
  LaserCoreWork* work = reinterpret_cast<LaserCoreWork*>(actor->work);
  if (work->state != kEventFire) {
    return MovePart(actor);
  }
  switch (work->step) {
    case 0:
      work->laser =
          g_actor_system.Create(kControlLaser, actor, 0.0f, -16.0f, 6, 0, work);
      if (work->laser == NULL) {
        OnDamage(actor, kEventAim);
        return 1;
      }
      ++work->step;
      work->timer = work->duration;
      // Fall through.
    case 1:
      if (--work->timer <= 0) {
        if (work->laser->control != NULL) {
          work->laser->control->OnEvent(work->laser, 2, 0);
        }
        ++work->step;
        work->laser = NULL;
        work->timer = 10;
      }
      break;
    case 2:
      if (--work->timer <= 0) {
        Schedule(actor, work->delay, kEventAim);
      }
      break;
  }
  return 1;
}

// Actor::work of control 44.
struct HomingCoreWork : PartWork {
  short interval;  // 0x54
  short delay;     // 0x56
};

// FUNCTION: WF 0x414650
void HomingCoreControl::Setup(Actor* actor, int rank) {
  HomingCoreWork* work = reinterpret_cast<HomingCoreWork*>(actor->work);
  short interval = rank / 35 * 8 + 8;
  work->interval = interval;
  work->delay = 120 - rank * 60 / 100;
  work->volley_time = interval;
}

// FUNCTION: WF 0x414700
int HomingCoreControl::OnCreate(Actor* actor, void* param) {
  InitCore(actor, param);
  reinterpret_cast<PartWork*>(actor->work)->flags &= ~PartWork::kAims;
  actor->SetSprite(g_pats.sys[0].Get(51));
  actor->debris = kControlSmallExplosion;
  OnDamage(actor, kEventIdle);
  return 1;
}

// FUNCTION: WF 0x414760
int HomingCoreControl::OnMove(Actor* actor) {
  HomingCoreWork* work = reinterpret_cast<HomingCoreWork*>(actor->work);
  if (work->state != kEventFire) {
    return MovePart(actor);
  }
  switch (work->step) {
    case 0:
      work->timer = work->interval;
      ++work->step;
      // Fall through.
    case 1:
      if (!(work->timer & 7) && g_actor_system.count() < 700) {
        g_actor_system.Create(kControlHomingMissile, NULL,
                              actor->screen.m[2][0], actor->screen.m[2][1], 11,
                              actor->ScreenAngle(), work);
        g_application.sound->channel(22)->Assign(&g_sounds[kSndFireMs], 0,
                                                 1.0f);
      }
      if (--work->timer <= 0) {
        Schedule(actor, work->delay, kEventIdle);
      }
      break;
  }
  return 1;
}

// Actor::work of control 45.
struct HomingMissileWork {
  EnmSlot* slot;       // 0x30, of the launcher
  unsigned int flags;  // 0x34
  PartWork* launcher;  // 0x38
  short homing;        // 0x3c, frames it still turns to the player
};

// FUNCTION: WF 0x414830
int HomingMissileControl::OnCreate(Actor* actor, void* param) {
  Prepare(actor, param);
  HomingMissileWork* work = reinterpret_cast<HomingMissileWork*>(actor->work);
  work->launcher = static_cast<PartWork*>(param);
  actor->team = 0x61;
  actor->debris = kControlSmallExplosion;
  actor->SetSprite(g_pats.sys[0].Get(72));
  actor->speed = work->launcher->rank * 0.014285714f + 4.0f;
  actor->angle = actor->start_angle;
  work->slot = work->launcher->slot;
  work->homing = work->launcher->rank * 180 / 100 + 40;
  return 1;
}

// FUNCTION: WF 0x414ac0
int HomingMissileControl::OnMove(Actor* actor) {
  HomingMissileWork* work = reinterpret_cast<HomingMissileWork*>(actor->work);
  if (actor->age > 30 && work->homing > 0) {
    actor->TurnTo(g_player, 8);
    actor->start_angle = actor->angle;
    --work->homing;
  }
  if (IsOffScreen(actor)) {
    work->homing = 0;
  }
  if (actor->age & 1) {
    g_actor_system.Create(kControlSmoke, NULL, actor->screen.m[2][0],
                          actor->screen.m[2][1], 12, 0, NULL);
  }
  return 1;
}

// Actor::work of control 21, the smoke of a missile.
struct SmokeWork {
  short alpha;  // 0x30
                // 0x32: padding
  float scale;  // 0x34
};

// The colors of the smoke by age (0: keep the color).
// GLOBAL: WF 0x45d568
D3DCOLOR g_smoke_colors[21] = {
    0xffffffff, 0, 0xfffefbb2, 0, 0xfffef97f, 0, 0, 0, 0xfffec15d, 0, 0, 0,
    0xffff8337, 0, 0,          0, 0xffc03d19, 0, 0, 0, 0,
};

// FUNCTION: WF 0x4148d0
int SmokeControl::OnCreate(Actor* actor, void* param) {
  actor->hit_points = 1;
  actor->team = 0;
  actor->SetSprite(g_pats.add[0].Get(24));
  actor->flags |= Actor::kAdditive;
  actor->color = 0xffffffff;
  SmokeWork* work = reinterpret_cast<SmokeWork*>(actor->work);
  work->scale = 0.5f;
  work->alpha = 0x80;
  actor->SetScale(0.5f);
  return 1;
}

// FUNCTION: WF 0x414940
int SmokeControl::OnMove(Actor* actor) {
  SmokeWork* work = reinterpret_cast<SmokeWork*>(actor->work);
  if (actor->age < 21) {
    if (g_smoke_colors[actor->age] != 0) {
      actor->color = g_smoke_colors[actor->age];
    }
    work->scale += 0.03f;
  } else if (actor->age == 21) {
    actor->SetSprite(g_pats.sys[0].Get(73));
    actor->flags &= ~Actor::kAdditive;
    actor->color = (work->alpha << 24) | 0xffffff;
    work->scale += 0.2f;
    actor->angle = rand() & 0x3ff;
  } else {
    work->alpha -= 4;
    if (work->alpha <= 0) {
      return 0;
    }
    actor->color = (work->alpha << 24) | 0xffffff;
  }
  actor->SetScale(work->scale);
  return 1;
}

// Actor::work of control 46.
struct SparkCoreWork : PartWork {
  short count;  // 0x54, sparks at a time
  short base;   // 0x56, of the speed (tenths)
  short range;  // 0x58, of the speed (tenths)
  short delay;  // 0x5a
};

// FUNCTION: WF 0x414b40
void SparkCoreControl::Setup(Actor* actor, int rank) {
  SparkCoreWork* work = reinterpret_cast<SparkCoreWork*>(actor->work);
  work->count = rank * 25 / 100 + 5;
  work->range = (rank >> 2) + 30;
  work->base = 25;
  work->delay = 120 - rank * 60 / 100;
}

// FUNCTION: WF 0x414ba0
int SparkCoreControl::Initialize() {
  memset(&desc_, 0, sizeof(desc_));
  desc_.color = 0xffffffff;
  HLSObject* sprite = g_pats.add[0].Get(25);
  desc_.sprite = sprite;
  desc_.flags = Actor::kAdditive;
  desc_.team = 9;
  desc_.hit_points = 1;
  desc_.speed = 4.0f;
  desc_.layer = 12;
  desc_.debris = 0;
  return 1;
}

// FUNCTION: WF 0x414c10
int SparkCoreControl::OnCreate(Actor* actor, void* param) {
  InitCore(actor, param);
  actor->SetSprite(g_pats.sys[0].Get(52));
  actor->debris = kControlSmallExplosion;
  OnDamage(actor, kEventAim);
  return 1;
}

// FUNCTION: WF 0x414c70
int SparkCoreControl::OnMove(Actor* actor) {
  SparkCoreWork* work = reinterpret_cast<SparkCoreWork*>(actor->work);
  if (work->state != kEventFire) {
    return MovePart(actor);
  }
  if (g_actor_system.count() < 700) {
    for (int i = 0; i < work->count; ++i) {
      desc_.slot = work->slot;
      float x = actor->screen.m[2][0];
      desc_.x = x + (rand() & 7) - 4.0f;
      float y = actor->screen.m[2][1];
      desc_.y = y + (rand() & 7) - 4.0f;
      desc_.start_angle = actor->ScreenAngle() + (rand() & 0x1f) - 16;
      desc_.angle = rand() & 0x3ff;
      desc_.speed = (rand() % work->range + work->base) * 0.1f;
      g_actor_system.Spawn(&desc_);
    }
    g_application.sound->channel(22)->Assign(&g_sounds[kSndFireMs], 0, 1.0f);
  }
  Schedule(actor, work->delay, kEventAim);
  return 1;
}

// Actor::work of control 49.
struct StreamCoreWork : PartWork {
  int start;        // 0x54, the age when the sweep started
  short sweep;      // 0x58, frames of the sweep
  short delay;      // 0x5a
  short amplitude;  // 0x5c, of the sweep
};

// FUNCTION: WF 0x414dc0
void StreamCoreControl::Setup(Actor* actor, int rank) {
  StreamCoreWork* work = reinterpret_cast<StreamCoreWork*>(actor->work);
  short sweep = rank * 240 / 100 + 120;
  work->sweep = sweep;
  work->delay = 180 - rank * 120 / 100;
  work->volley_time = sweep;
}

// FUNCTION: WF 0x414e20
int StreamCoreControl::Initialize() {
  memset(&desc_, 0, sizeof(desc_));
  desc_.color = 0xffffffff;
  HLSObject* sprite = g_pats.sys[0].Get(66);
  desc_.sprite = sprite;
  desc_.flags = Actor::kFaceStart;
  desc_.team = 9;
  desc_.hit_points = 1;
  desc_.speed = 6.0f;
  desc_.layer = 13;
  return 1;
}

// FUNCTION: WF 0x414e80
int StreamCoreControl::OnCreate(Actor* actor, void* param) {
  InitCore(actor, param);
  actor->SetSprite(g_pats.sys[0].Get(54));
  actor->debris = kControlSmallExplosion;
  StreamCoreWork* work = reinterpret_cast<StreamCoreWork*>(actor->work);
  work->flags &= ~PartWork::kAims;
  work->amplitude = (work->high - work->low) / 2;
  work->angle = work->low + work->amplitude;
  work->turret->start_angle = work->angle;
  work->turret->angle = work->turret->start_angle;
  OnDamage(actor, kEventIdle);
  return 1;
}

// FUNCTION: WF 0x414f20
int StreamCoreControl::OnMove(Actor* actor) {
  StreamCoreWork* work = reinterpret_cast<StreamCoreWork*>(actor->work);
  if (work->state != kEventFire) {
    return MovePart(actor);
  }
  switch (work->step) {
    case 0:
      work->start = actor->age;
      work->timer = work->sweep;
      ++work->step;
      // Fall through.
    case 1:
      work->turret->angle =
          static_cast<short>(
              work->amplitude *
              g_sin_table[((actor->age - work->start) * 2) & 0x3ff]) +
          work->angle;
      if (!(work->timer & 7) && g_actor_system.count() < 700) {
        desc_.x = actor->screen.m[2][0];
        desc_.y = actor->screen.m[2][1];
        desc_.start_angle = actor->ScreenAngle();
        desc_.slot = work->slot;
        g_actor_system.Spawn(&desc_);
        g_application.sound->channel(17)->Assign(&g_sounds[kSndFireBl], 0,
                                                 1.0f);
      }
      if (--work->timer <= 0) {
        OnDamage(actor, kEventReturn);
        work->timer = work->delay;
      }
      break;
  }
  return 1;
}

// Control 43 -----------------------------------------------------------------

// The animations of the beam by LaserCoreWork::mode.
// GLOBAL: WF 0x45d518
short g_beam_scripts[3][4] = {
    {17, 40, 18, -1},
    {17, 40, 19, -1},
    {17, 40, 20, -1},
};
// GLOBAL: WF 0x45d530
AnmData g_beam_anims[3] = {
    {&g_pats.add[0], g_beam_scripts[0]},
    {&g_pats.add[0], g_beam_scripts[1]},
    {&g_pats.add[0], g_beam_scripts[2]},
};
// The beam stops after 8 segments outside this rectangle.
// GLOBAL: WF 0x45d548
FloatRect g_beam_bounds = {-120.0f, -120.0f, 760.0f, 600.0f};
// The width of the beam by LaserCoreWork::mode.
// GLOBAL: WF 0x45d558
float g_beam_scales[3] = {1.0f, 1.5f, 2.0f};

// FUNCTION: WF 0x414210
int LaserControl::OnCreate(Actor* actor, void* param) {
  LaserWork* work = reinterpret_cast<LaserWork*>(actor->work);
  work->owner = static_cast<LaserCoreWork*>(param);
  work->sound = 0;
  actor->hit_points = 1;
  actor->team = 0;
  beam_desc_.slot = work->owner->slot;
  beam_desc_.y = -24.0f;
  beam_desc_.parent = actor;
  beam_desc_.sprite = g_anm_sys.Play(&g_beam_anims[work->owner->mode]);
  work->head = g_actor_system.Spawn(&beam_desc_);
  if (work->head == NULL) {
    return 0;
  }
  int angle = static_cast<short>(actor->ScreenAngle());
  float dx = g_sin_table[angle & 0x3ff] * 42.0f;
  float dy = g_sin_table[(angle + 0x100) & 0x3ff] * -42.0f;
  float x = actor->parent->screen.m[2][0];
  float y = actor->parent->screen.m[2][1];
  beam_desc_.y = -42.0f;
  beam_desc_.parent = work->head;
  for (int i = 0; i < 20; ++i) {
    beam_desc_.sprite = g_anm_sys.Play(&g_beam_anims[work->owner->mode]);
    if (g_actor_system.Spawn(&beam_desc_) == NULL) {
      return 0;
    }
    beam_desc_.y -= 42.0f;
    x += dx;
    y += dy;
    if (i > 8 && (x < g_beam_bounds.left || x > g_beam_bounds.right ||
                  y < g_beam_bounds.top || y > g_beam_bounds.bottom)) {
      break;
    }
  }
  glow_desc_.parent = actor;
  work->glow = g_actor_system.Spawn(&glow_desc_);
  if (work->glow == NULL) {
    return 0;
  }
  work->scale = g_beam_scales[work->owner->mode];
  work->glow->SetScale(work->scale);
  work->timer = 0;
  g_application.sound->channel(19)->Assign(&g_sounds[kSndFireLs1], 0, 1.0f);
  ++sound_users_[0];
  work->sound = 0;
  return 1;
}

// FUNCTION: WF 0x414480
int LaserControl::OnMove(Actor* actor) {
  LaserWork* work = reinterpret_cast<LaserWork*>(actor->work);
  // The beam flickers.
  int offset = -6 - (rand() & 0x1f);
  Actor* head = work->head;
  head->transform->m[2][1] = static_cast<float>(offset);
  head->flags |= Actor::kMoved;
  work->glow->SetScale(((rand() & 0x1f) + 64) * work->scale / 64.0f);
  if (actor->age == 40) {
    if (--sound_users_[0] == 0) {
      g_application.sound->channel(19)->Stop();
    }
    g_application.sound->channel(20)->Assign(&g_sounds[kSndFireLs2], 0, 1.0f);
    ++sound_users_[1];
    work->sound = 1;
  }
  if (work->timer != 0) {
    if (--work->timer <= 0) {
      return 0;
    }
  }
  return 1;
}

// FUNCTION: WF 0x414550
void LaserControl::OnEvent(Actor* actor, int event, int targets) {
  LaserWork* work = reinterpret_cast<LaserWork*>(actor->work);
  if (event != 2 || work->sound == 2) {
    return;
  }
  // The beam turns into its fading sprite.
  Actor* segment = work->head;
  segment->SetSprite(g_pats.add[0].Get(17));
  for (segment = segment->first_child; segment != NULL;
       segment = segment->prev_sibling) {
    segment->SetSprite(g_pats.add[0].Get(17));
  }
  work->scale = 1.0f;
  switch (work->sound) {
    case 0:
      if (--sound_users_[0] == 0) {
        g_application.sound->channel(19)->Stop();
      }
      break;
    case 1:
      if (--sound_users_[1] == 0) {
        g_application.sound->channel(20)->Stop();
      }
      break;
  }
  g_application.sound->channel(21)->Assign(&g_sounds[kSndFireLs3], 0, 1.0f);
  work->timer = 10;
  work->sound = 2;
}

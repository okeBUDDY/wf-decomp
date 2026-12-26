// TaskBase: a Node that unlinks itself from the tree when destroyed
// (vtable 0x451544).
#ifndef WF_TASK_H_
#define WF_TASK_H_

#include "node.h"

// VTABLE: WF 0x451544
class TaskBase : public Node {
 public:
  TaskBase();           // 0x402780
  virtual ~TaskBase();  // 0x402880, scalar deleting dtor 0x402860
};

// Functions annotated by symbol: compiler-generated destructors and inline,
// macro-made or ICF-folded functions, which have no line of their own.

// SYNTHETIC: WF 0x402860
// TaskBase::`scalar deleting destructor'

#endif  // WF_TASK_H_

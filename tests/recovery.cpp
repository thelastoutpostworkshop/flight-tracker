#include "../Recovery.h"
#include <cassert>
void testRecovery() {
  using namespace tracker;
  for (int mask=0;mask<16;++mask) {
    assert(bootVerdict(false,mask&1,mask&2,mask&4,mask&8)==Verdict::Skip);
    assert(bootVerdict(true,mask&1,mask&2,mask&4,mask&8)==
        (mask==15 ? Verdict::Accept:Verdict::RollBack));
  }
}

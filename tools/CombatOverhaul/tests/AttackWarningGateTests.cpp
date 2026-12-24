#include "Game/Component/CombatOverhaul/AttackWarningGate.hpp"

#include <cassert>
#include <cstring>


using namespace CombatOverhaulDetail;


static ATTACKWARNINGGATE NewGate(void)
{
    ATTACKWARNINGGATE gate;
    std::memset(&gate, 0x00, sizeof(gate));
    return gate;
}


int main(void)
{
    // A-A-A and A-B-C: one opener for one continuous attack order.
    ATTACKWARNINGGATE aaa = NewGate();
    assert(TryOpenAttackSequence(aaa, true, 100));
    assert(!TryOpenAttackSequence(aaa, true, 100));
    assert(!TryOpenAttackSequence(aaa, true, 100));

    ATTACKWARNINGGATE abc = NewGate();
    assert(TryOpenAttackSequence(abc, true, 200));
    assert(!TryOpenAttackSequence(abc, true, 200));
    assert(!TryOpenAttackSequence(abc, true, 200));

    // A multi-hit motion never becomes a second opener.
    ATTACKWARNINGGATE multiHit = NewGate();
    assert(TryOpenAttackSequence(multiHit, false, 0));
    assert(!TryOpenAttackSequence(multiHit, false, 0));

    // Standalone normal/special attacks re-arm only after an explicit end.
    ATTACKWARNINGGATE standalone = NewGate();
    assert(TryOpenAttackSequence(standalone, true, 300));
    assert(!TryOpenAttackSequence(standalone, true, 300));
    EndAttackSequence(standalone);
    assert(TryOpenAttackSequence(standalone, true, 300));

    // An interruption/cancel re-arms.  A changed action key alone is not
    // treated as proof that a direct attack-to-attack chain ended.
    EndAttackSequence(standalone);
    assert(TryOpenAttackSequence(standalone, true, 400));
    assert(!TryOpenAttackSequence(standalone, true, 401));
    EndAttackSequence(standalone);
    assert(TryOpenAttackSequence(standalone, true, 401));

    // Each enemy owns a separate gate.
    ATTACKWARNINGGATE enemyA = NewGate();
    ATTACKWARNINGGATE enemyB = NewGate();
    assert(TryOpenAttackSequence(enemyA, true, 500));
    assert(TryOpenAttackSequence(enemyB, true, 500));
    assert(!TryOpenAttackSequence(enemyA, true, 500));
    assert(!TryOpenAttackSequence(enemyB, true, 500));

    // Late publication of an action key is adopted without a retrigger.
    ATTACKWARNINGGATE lateKey = NewGate();
    assert(TryOpenAttackSequence(lateKey, false, 0));
    assert(!TryOpenAttackSequence(lateKey, true, 600));
    assert(!TryOpenAttackSequence(lateKey, true, 600));

    return 0;
}

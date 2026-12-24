#pragma once


namespace CombatOverhaulDetail
{
    // Per-enemy latch for one warning per continuous AI attack order.  The
    // surrounding combat code decides when an action has genuinely ended;
    // this helper only decides whether an eligible attack is its opener.
    struct ATTACKWARNINGGATE
    {
        bool m_bSequenceActive;
        bool m_bHasActionKey;
        int  m_iActionKey;
    };


    inline void EndAttackSequence(ATTACKWARNINGGATE& rGate)
    {
        rGate.m_bSequenceActive = false;
        rGate.m_bHasActionKey = false;
        rGate.m_iActionKey = 0;
    };


    inline bool TryOpenAttackSequence(ATTACKWARNINGGATE& rGate, bool bHasActionKey, int iActionKey)
    {
        if (!rGate.m_bSequenceActive)
        {
            rGate.m_bSequenceActive = true;
            rGate.m_bHasActionKey = bHasActionKey;
            rGate.m_iActionKey = (bHasActionKey ? iActionKey : 0);
            return true;
        };

        // Some enemies enter the attack status just before publishing their
        // order.  Adopt that key without treating the follow-up as an opener.
        if (bHasActionKey && !rGate.m_bHasActionKey)
        {
            rGate.m_bHasActionKey = true;
            rGate.m_iActionKey = iActionKey;
        };

        // Even a changed action key is not enough by itself to prove that a
        // direct attack-to-attack transition ended the previous combo.  The
        // owner must observe neutral/recovery/interruption and explicitly end
        // the sequence before another opener is admitted.

        return false;
    };
};

// CrewSlotForQual.h -- FindCrewSlotForQual, shared by CampaignUtils.cpp and CareerUtils.cpp. Each file includes it where its own copy stood (every caller follows).
// Searches the compartments (11) of the current campaign's boat for a crew slot whose required qualification is
// `qual'.  On success *comp is the compartment's type and *slot the slot index in it; otherwise both are -1.
// Needs GIC() and g_CampaignMode first.
#ifndef SH3_PAGES_CREWSLOTFORQUAL_H
#define SH3_PAGES_CREWSLOTFORQUAL_H

// FITTED: the inline FindCrewSlotForQual both career objects saw.  LoadPlayerSubmarine and SetCampaignDate keep
// comp/slot in the frame slots of dead locals, which cl does only when it has the callee's body (the address does
// not escape); with a declaration only both lose MATCH.  Its out-of-line copy folds into CareerUtils' 0x43df60.
// FUNCTION: SH3 0x0043df60
inline void FindCrewSlotForQual(int* comp, int* slot, int qual)
{
    for (*comp = 0; *comp < 11; (*comp)++) {
        for (*slot = 0; *slot < GIC()->m_comps[g_CampaignMode][*comp].m_count; (*slot)++) {
            if (GIC()->m_comps[g_CampaignMode][*comp].m_slots[*slot] == qual) {
                *comp = GIC()->m_comps[g_CampaignMode][*comp].m_type;
                return;
            }
        }
    }
    *comp = -1;
    *slot = -1;
}

#endif

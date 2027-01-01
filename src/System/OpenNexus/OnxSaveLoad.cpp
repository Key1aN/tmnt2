#include "OnxSaveLoad.hpp"
#include "Save/SaveProfileManager.hpp"

COnxSaveLoadFlow::COnxSaveLoadFlow(MODE mode, CSaveLoadFrameBase* pFrame, CSaveLoadDataBase* pData)
    : CSaveLoadFlow(mode, pFrame, pData) {}

COnxSaveLoadFlow::~COnxSaveLoadFlow(void) {}

void COnxSaveLoadFlow::Initialize(void) {
    m_done = false;
}

void COnxSaveLoadFlow::Terminate(void) {}

bool COnxSaveLoadFlow::Run(void) {
    m_done = true;
    return true;
}

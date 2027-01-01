#include "OnxInputsDevice.hpp"
#include "OnxPhysicalController.hpp"

COnxInputsDevice::COnxInputsDevice(void) {
    m_iControllerMax = 4;
    m_iLockedMax = 4;
    m_ppPhysicalController = new IPhysicalController*[m_iControllerMax];
    m_pbLockList = new bool[m_iControllerMax];
    for (int32 i = 0; i < m_iControllerMax; ++i) {
        m_ppPhysicalController[i] = new COnxPhysicalController(i, i == 0);
        m_pbLockList[i] = false;
    }
}

COnxInputsDevice::~COnxInputsDevice(void) {
    Stop();
    for (int32 i = 0; i < m_iControllerMax; ++i) {
        delete m_ppPhysicalController[i];
    }
    delete[] m_ppPhysicalController;
    delete[] m_pbLockList;
    m_ppPhysicalController = nullptr;
    m_pbLockList = nullptr;
}

bool COnxInputsDevice::Start(void) {
    return true;
}

void COnxInputsDevice::Stop(void) {
    if (!m_ppPhysicalController) return;
    for (int32 i = 0; i < m_iControllerMax; ++i) {
        if (m_ppPhysicalController[i]) m_ppPhysicalController[i]->Close();
    }
}

void COnxInputsDevice::Sync(void) {
    for (int32 i = 0; i < m_iControllerMax; ++i) {
        if (m_ppPhysicalController[i]) m_ppPhysicalController[i]->Update();
    }
    SyncVirtualController();
}

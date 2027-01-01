#pragma once

#include "System/Common/Typedefs.hpp"
#include "System/Common/SaveLoad/SaveLoadFlow.hpp"

class COnxSaveLoadFlow : public CSaveLoadFlow {
public:
    COnxSaveLoadFlow(MODE mode, CSaveLoadFrameBase* pFrame, CSaveLoadDataBase* pData);
    virtual ~COnxSaveLoadFlow(void) override;
    virtual void Initialize(void) override;
    virtual void Terminate(void) override;
    virtual bool Run(void) override;

private:
    bool m_done = false;
};

#pragma once

#include "System/Common/Typedefs.hpp"
#include "System/Common/Framework.hpp"
#include "Runtime/OnxRuntime.hpp"

class COnxGraphicsDevice;

class COnxFramework : public CFramework {
public:
    static void SetLaunchOptions(const opennexus::OnxLaunchOptions& opts);
    static const opennexus::OnxLaunchOptions& GetLaunchOptions(void);

    COnxFramework(void);
    virtual ~COnxFramework(void) override;
    virtual bool Initialize(void) override;
    virtual void Terminate(void) override;
    virtual void Run(void) override;
    virtual bool IsEnded(void) const override;

private:
    COnxGraphicsDevice* m_pOnxGraphics = nullptr;
    int m_frameCount = 0;
    bool m_quitRequested = false;
};

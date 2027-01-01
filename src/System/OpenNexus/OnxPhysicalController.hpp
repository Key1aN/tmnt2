#pragma once

#include "System/Common/Typedefs.hpp"
#include "System/Common/Controller.hpp"

struct SDL_Gamepad;

class COnxPhysicalController : public IPhysicalController {
public:
    explicit COnxPhysicalController(int32 port, bool isKeyboard);
    virtual ~COnxPhysicalController(void) override;
    virtual void Close(void) override;
    virtual void Update(void) override;
    virtual void SetVibration(uint32 uVibMax, int32 iVibFrame) override;
    static void SetInjectedDigital(uint32 mask);

private:
    bool m_isKeyboard = false;
    SDL_Gamepad* m_gamepad = nullptr;
};

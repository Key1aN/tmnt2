#include "OnxPhysicalController.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstring>

namespace {
uint32 g_injectedDigital = 0;
}

void COnxPhysicalController::SetInjectedDigital(uint32 mask) {
    g_injectedDigital = mask;
}

COnxPhysicalController::COnxPhysicalController(int32 port, bool isKeyboard)
    : m_isKeyboard(isKeyboard) {
    m_info.m_iPhysicalPort = port;
    m_info.m_eState = isKeyboard ? CController::STATE_CONNECT : CController::STATE_UNCONNECT;
}

COnxPhysicalController::~COnxPhysicalController(void) {
    Close();
}

void COnxPhysicalController::Close(void) {
    if (m_gamepad) {
        SDL_CloseGamepad(m_gamepad);
        m_gamepad = nullptr;
    }
}

void COnxPhysicalController::SetVibration(uint32 uVibMax, int32 iVibFrame) {
    IPhysicalController::SetVibration(uVibMax, iVibFrame);
    if (m_gamepad && m_info.m_bVibEnable) {
        const Uint16 amp = static_cast<Uint16>(std::min<uint32>(uVibMax * 257u, 65535u));
        SDL_RumbleGamepad(m_gamepad, amp, amp, static_cast<Uint32>(std::max(0, iVibFrame) * 16));
    }
}

void COnxPhysicalController::Update(void) {
    m_info.m_digitalOld = m_info.m_digital;
    m_info.m_digital = 0;
    std::memset(m_info.m_aAnalog, 0, sizeof(m_info.m_aAnalog));

    if (m_isKeyboard) {
        m_info.m_eState = CController::STATE_CONNECT;
        const bool* keys = SDL_GetKeyboardState(nullptr);
        if (keys) {
            if (keys[SDL_SCANCODE_W] || keys[SDL_SCANCODE_UP])    m_info.m_digital |= CController::DIGITAL_LUP;
            if (keys[SDL_SCANCODE_S] || keys[SDL_SCANCODE_DOWN])  m_info.m_digital |= CController::DIGITAL_LDOWN;
            if (keys[SDL_SCANCODE_A] || keys[SDL_SCANCODE_LEFT])  m_info.m_digital |= CController::DIGITAL_LLEFT;
            if (keys[SDL_SCANCODE_D] || keys[SDL_SCANCODE_RIGHT]) m_info.m_digital |= CController::DIGITAL_LRIGHT;
            if (keys[SDL_SCANCODE_J] || keys[SDL_SCANCODE_Z])     m_info.m_digital |= CController::DIGITAL_RLEFT;   // Light attack
            if (keys[SDL_SCANCODE_K] || keys[SDL_SCANCODE_X])     m_info.m_digital |= CController::DIGITAL_RUP;     // Heavy attack
            if (keys[SDL_SCANCODE_SPACE] || keys[SDL_SCANCODE_C]) m_info.m_digital |= CController::DIGITAL_RDOWN;   // Jump / OK
            if (keys[SDL_SCANCODE_L] || keys[SDL_SCANCODE_V])     m_info.m_digital |= CController::DIGITAL_RRIGHT;  // Shuriken
            if (keys[SDL_SCANCODE_LSHIFT])                        m_info.m_digital |= CController::DIGITAL_R1;      // Dash
            if (keys[SDL_SCANCODE_Q])                             m_info.m_digital |= CController::DIGITAL_L1;      // Guard
            if (keys[SDL_SCANCODE_E])                             m_info.m_digital |= CController::DIGITAL_R2;      // Special
            if (keys[SDL_SCANCODE_RETURN])                        m_info.m_digital |= CController::DIGITAL_START;
            if (keys[SDL_SCANCODE_ESCAPE])                        m_info.m_digital |= CController::DIGITAL_SELECT;

            const int16 lx = static_cast<int16>(((m_info.m_digital & CController::DIGITAL_LRIGHT) ? 32767 : 0) -
                                                ((m_info.m_digital & CController::DIGITAL_LLEFT) ? 32767 : 0));
            const int16 ly = static_cast<int16>(((m_info.m_digital & CController::DIGITAL_LDOWN) ? 32767 : 0) -
                                                ((m_info.m_digital & CController::DIGITAL_LUP) ? 32767 : 0));
            m_info.m_aAnalog[CController::ANALOG_LSTICK_X] = lx;
            m_info.m_aAnalog[CController::ANALOG_LSTICK_Y] = ly;
        }
        m_info.m_digital |= g_injectedDigital;
    } else {
        if (!m_gamepad) {
            int count = 0;
            if (SDL_JoystickID* ids = SDL_GetGamepads(&count)) {
                const int gpIndex = m_info.m_iPhysicalPort - 1;
                if (gpIndex >= 0 && gpIndex < count) {
                    m_gamepad = SDL_OpenGamepad(ids[gpIndex]);
                }
                SDL_free(ids);
            }
        }
        if (m_gamepad && SDL_GamepadConnected(m_gamepad)) {
            m_info.m_eState = CController::STATE_CONNECT;
            if (SDL_GetGamepadButton(m_gamepad, SDL_GAMEPAD_BUTTON_DPAD_UP))    m_info.m_digital |= CController::DIGITAL_LUP;
            if (SDL_GetGamepadButton(m_gamepad, SDL_GAMEPAD_BUTTON_DPAD_DOWN))  m_info.m_digital |= CController::DIGITAL_LDOWN;
            if (SDL_GetGamepadButton(m_gamepad, SDL_GAMEPAD_BUTTON_DPAD_LEFT))  m_info.m_digital |= CController::DIGITAL_LLEFT;
            if (SDL_GetGamepadButton(m_gamepad, SDL_GAMEPAD_BUTTON_DPAD_RIGHT)) m_info.m_digital |= CController::DIGITAL_LRIGHT;
            if (SDL_GetGamepadButton(m_gamepad, SDL_GAMEPAD_BUTTON_SOUTH))        m_info.m_digital |= CController::DIGITAL_RDOWN;
            if (SDL_GetGamepadButton(m_gamepad, SDL_GAMEPAD_BUTTON_EAST))         m_info.m_digital |= CController::DIGITAL_RRIGHT;
            if (SDL_GetGamepadButton(m_gamepad, SDL_GAMEPAD_BUTTON_WEST))         m_info.m_digital |= CController::DIGITAL_RLEFT;
            if (SDL_GetGamepadButton(m_gamepad, SDL_GAMEPAD_BUTTON_NORTH))        m_info.m_digital |= CController::DIGITAL_RUP;
            if (SDL_GetGamepadButton(m_gamepad, SDL_GAMEPAD_BUTTON_LEFT_SHOULDER))  m_info.m_digital |= CController::DIGITAL_L1;
            if (SDL_GetGamepadButton(m_gamepad, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER)) m_info.m_digital |= CController::DIGITAL_R1;
            if (SDL_GetGamepadButton(m_gamepad, SDL_GAMEPAD_BUTTON_START))        m_info.m_digital |= CController::DIGITAL_START;
            if (SDL_GetGamepadButton(m_gamepad, SDL_GAMEPAD_BUTTON_BACK))         m_info.m_digital |= CController::DIGITAL_SELECT;

            m_info.m_aAnalog[CController::ANALOG_LSTICK_X] = SDL_GetGamepadAxis(m_gamepad, SDL_GAMEPAD_AXIS_LEFTX);
            m_info.m_aAnalog[CController::ANALOG_LSTICK_Y] = SDL_GetGamepadAxis(m_gamepad, SDL_GAMEPAD_AXIS_LEFTY);
            m_info.m_aAnalog[CController::ANALOG_RSTICK_X] = SDL_GetGamepadAxis(m_gamepad, SDL_GAMEPAD_AXIS_RIGHTX);
            m_info.m_aAnalog[CController::ANALOG_RSTICK_Y] = SDL_GetGamepadAxis(m_gamepad, SDL_GAMEPAD_AXIS_RIGHTY);
        } else {
            m_info.m_eState = CController::STATE_UNCONNECT;
        }
    }

    m_info.m_digitalTrigger = m_info.m_digital & (~m_info.m_digitalOld);
    m_info.m_digitalRelease = (~m_info.m_digital) & m_info.m_digitalOld;
    m_info.m_digitalRepeat = m_info.m_digitalTrigger;
}

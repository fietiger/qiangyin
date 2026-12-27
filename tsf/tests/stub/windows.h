#pragma once
// 假 windows.h：只供 keyhandler_test 在 Linux/macOS 上编译 KeyHandler.cpp。
//
// KeyHandler 是纯按键逻辑，不依赖 TSF，只用到虚拟键码常量和
// GetKeyState() 查 Shift/Ctrl/Alt 状态。这里把键码按 Win32 真值定义，
// GetKeyState 改读测试可控的全局开关，于是整套按键状态机可以在
// 没有 Windows 的机器上跑。
//
// 注意：这不是 Windows 兼容层。真实 TSF 注册、候选窗、应用内输入
// 仍然只能在 Windows 上实测，本测试只验按键逻辑这一层。
#include <cstdint>

using UINT = unsigned int;
using LPARAM = intptr_t;
using WPARAM = uintptr_t;
using SHORT = short;

// Win32 虚拟键码（真值，勿改）
#define VK_BACK 0x08
#define VK_TAB 0x09
#define VK_RETURN 0x0D
#define VK_SHIFT 0x10
#define VK_CONTROL 0x11
#define VK_MENU 0x12
#define VK_CAPITAL 0x14
#define VK_ESCAPE 0x1B
#define VK_SPACE 0x20
#define VK_LEFT 0x25
#define VK_UP 0x26
#define VK_RIGHT 0x27
#define VK_DOWN 0x28
#define VK_ADD 0x6B
#define VK_LSHIFT 0xA0
#define VK_RSHIFT 0xA1
#define VK_OEM_1 0xBA      // ; :
#define VK_OEM_PLUS 0xBB   // = +
#define VK_OEM_COMMA 0xBC  // , <
#define VK_OEM_MINUS 0xBD  // - _
#define VK_OEM_PERIOD 0xBE // . >
#define VK_OEM_2 0xBF      // / ?
#define VK_OEM_3 0xC0      // ` ~
#define VK_OEM_4 0xDB      // [ {
#define VK_OEM_5 0xDC      // \ |
#define VK_OEM_6 0xDD      // ] }
#define VK_OEM_7 0xDE      // ' "

// 测试开关：由 keyhandler_test.cpp 定义，模拟修饰键的物理状态
extern bool g_shift;
extern bool g_ctrl;
extern bool g_alt;

inline SHORT GetKeyState(int vk) {
    bool down = false;
    if (vk == VK_SHIFT || vk == VK_LSHIFT || vk == VK_RSHIFT) down = g_shift;
    else if (vk == VK_CONTROL) down = g_ctrl;
    else if (vk == VK_MENU) down = g_alt;
    return down ? static_cast<SHORT>(0x8000) : static_cast<SHORT>(0);
}

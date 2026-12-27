// KeyHandler 按键逻辑测试（无需 Windows）
//
// 背景：2026-12-28 用户报告打书名号出《〈。查下来标点表把双线/单线
// 一起写进了输出串，且非组字时 ; ' 与 Shift+数字被 WouldEatKey 挡在
// 标点表门外、打出半角符号。这套测试就是为钉住这类回归而加的。
//
// 原理：KeyHandler 是纯逻辑，只依赖键码常量和 GetKeyState。配合
// stub/windows.h（假键码 + 可控的修饰键开关）、假宿主（记录上屏文本）
// 和假候选查询（固定返回好/号/豪），在 Linux/macOS 上模拟 TSF 的
// 按键顺序：WouldEatKey（OnTestKeyDown）→ HandleKeyDown（OnKeyDown）。
// 两者的吃/放行决策必须一致，不一致直接判失败——历史上标点 bug
// 正是出在这里。
//
// 边界：本测试只验按键逻辑。TSF 注册、候选窗、真实应用内输入、
// TextService 的 EnsureContext 闸门都不在覆盖范围内，仍需 Windows 实测。
//
// 运行（仓库根目录）：
//   g++ -std=c++17 -Wall -Itsf/tests/stub -Itsf/src
//       tsf/tests/keyhandler_test.cpp tsf/src/KeyHandler.cpp
//       -o /tmp/keyhandler_test && /tmp/keyhandler_test
// CI 的 linux job 每次 push 自动跑。

#include <cstdio>
#include <string>
#include <vector>

// stub/windows.h 里 GetKeyState 读的修饰键开关
bool g_shift = false;
bool g_ctrl = false;
bool g_alt = false;

#include "KeyHandler.h"

using namespace qy;

namespace {

// 假宿主：记录上屏文本（每次上屏后加 | 分隔，便于看清分几次上屏），
// 并像 TextService 那样把标点开关回写进 Settings。
struct Host : IKeyHandlerHost {
    std::string out;
    Settings* settings = nullptr;
    bool addWordOpened = false;
    void OnCompositionStarted() override {}
    void OnCompositionUpdated(const std::string&) override {}
    void OnCommitText(const std::string& t) override { out += t; out += "|"; }
    void OnCancelComposition() override {}
    void OnModeChanged(bool) override {}
    void OnFullShapeChanged(bool) override {}
    void OnPunctChanged(bool chinesePunct) override {
        if (settings) settings->chinesePunct = chinesePunct;
    }
    void OnOpenAddWord() override { addWordOpened = true; }
};

// 假候选查询：任何编码都返回好/号/豪
std::vector<Candidate> FakeQuery(const std::string& buf, void*) {
    return {{u8"好", buf}, {u8"号", buf}, {u8"豪", buf}};
}

struct Fixture {
    Host host;
    Settings settings;
    KeyHandler kh;
    Fixture() : kh(&host) {
        host.settings = &settings;
        kh.SetSettings(&settings);
        kh.SetEngineQuery(FakeQuery, nullptr);
        g_shift = g_ctrl = g_alt = false;
    }
};

int g_fails = 0;
int g_total = 0;

// 模拟一次完整按键：修饰键按下 → WouldEatKey → HandleKeyDown → 修饰键松开。
// 返回 HandleKeyDown 是否吃掉该键；WouldEatKey 与它不一致记一次失败。
bool Press(Fixture& f, UINT vk, bool shift = false, bool ctrl = false) {
    g_shift = shift;
    g_ctrl = ctrl;
    if (shift) f.kh.HandleKeyDown(VK_SHIFT, 0);
    bool wouldEat = f.kh.WouldEatKey(vk, 0);
    bool handled = f.kh.HandleKeyDown(vk, 0);
    if (wouldEat != handled) {
        std::printf("FAIL WouldEatKey/HandleKeyDown 不一致 vk=0x%02X shift=%d "
                    "wouldEat=%d handled=%d\n", vk, shift, wouldEat, handled);
        g_fails++;
    }
    if (shift) {
        g_shift = false;
        f.kh.HandleKeyUp(VK_SHIFT, 0);
    }
    g_ctrl = false;
    return handled;
}

void Check(const char* name, bool handled, const std::string& got,
           const std::string& want) {
    g_total++;
    bool ok = handled && got == want;
    std::printf("%s %s got=[%s] want=[%s]\n", ok ? "PASS" : "FAIL", name,
                got.c_str(), want.c_str());
    if (!ok) g_fails++;
}

void CheckPassthrough(const char* name, bool handled, const std::string& got) {
    g_total++;
    bool ok = !handled && got.empty();
    std::printf("%s %s handled=%d out=[%s] (应放行且无上屏)\n",
                ok ? "PASS" : "FAIL", name, handled, got.c_str());
    if (!ok) g_fails++;
}

void CheckTrue(const char* name, bool cond) {
    g_total++;
    std::printf("%s %s\n", cond ? "PASS" : "FAIL", name);
    if (!cond) g_fails++;
}

} // namespace

int main() {
    // ---- 书名号与常用标点（非组字）----
    { Fixture f; Check(u8"Shift+, 出《", Press(f, VK_OEM_COMMA, true), f.host.out, u8"《|"); }
    { Fixture f; Check(u8"Shift+. 出》", Press(f, VK_OEM_PERIOD, true), f.host.out, u8"》|"); }
    { Fixture f; Check(u8", 出，", Press(f, VK_OEM_COMMA), f.host.out, u8"，|"); }
    { Fixture f; Check(u8". 出。", Press(f, VK_OEM_PERIOD), f.host.out, u8"。|"); }
    { Fixture f; Check(u8"; 出；", Press(f, VK_OEM_1), f.host.out, u8"；|"); }
    { Fixture f; Check(u8"Shift+; 出：", Press(f, VK_OEM_1, true), f.host.out, u8"：|"); }
    { Fixture f; Check(u8"' 出’", Press(f, VK_OEM_7), f.host.out, u8"’|"); }
    { Fixture f; Check(u8"Shift+' 出“", Press(f, VK_OEM_7, true), f.host.out, u8"“|"); }
    { Fixture f; Check(u8"/ 出、", Press(f, VK_OEM_2), f.host.out, u8"、|"); }
    { Fixture f; Check(u8"Shift+/ 出？", Press(f, VK_OEM_2, true), f.host.out, u8"？|"); }
    { Fixture f; Check(u8"[ 出【", Press(f, VK_OEM_4), f.host.out, u8"【|"); }
    { Fixture f; Check(u8"] 出】", Press(f, VK_OEM_6), f.host.out, u8"】|"); }
    { Fixture f; Check(u8"Shift+- 出——", Press(f, VK_OEM_MINUS, true), f.host.out, u8"——|"); }

    // ---- Shift+数字标点（非组字）----
    { Fixture f; Check(u8"Shift+1 出！", Press(f, '1', true), f.host.out, u8"！|"); }
    { Fixture f; Check(u8"Shift+4 出￥", Press(f, '4', true), f.host.out, u8"￥|"); }
    { Fixture f; Check(u8"Shift+6 出……", Press(f, '6', true), f.host.out, u8"……|"); }
    { Fixture f; Check(u8"Shift+9 出（", Press(f, '9', true), f.host.out, u8"（|"); }
    { Fixture f; Check(u8"Shift+0 出）", Press(f, '0', true), f.host.out, u8"）|"); }

    // ---- 组字中选字（无 Shift 的数字/;/')----
    { Fixture f; Press(f, 'H'); Press(f, 'C');
      Check(u8"组字中 ; 选第2候选", Press(f, VK_OEM_1), f.host.out, u8"号|"); }
    { Fixture f; Press(f, 'H');
      Check(u8"组字中 ' 选第3候选", Press(f, VK_OEM_7), f.host.out, u8"豪|"); }
    { Fixture f; Press(f, 'H');
      Check(u8"组字中 2 选第2候选", Press(f, '2'), f.host.out, u8"号|"); }
    { Fixture f; Press(f, 'H');
      Check(u8"组字中空格上屏首选", Press(f, VK_SPACE), f.host.out, u8"好|"); }

    // ---- 组字中带 Shift 的标点：先上屏组字，再出标点（不是选字）----
    { Fixture f; Press(f, 'H');
      Check(u8"组字中 Shift+1 上屏+！", Press(f, '1', true), f.host.out, u8"好|！|"); }
    { Fixture f; Press(f, 'H');
      Check(u8"组字中 Shift+, 上屏+《", Press(f, VK_OEM_COMMA, true), f.host.out, u8"好|《|"); }
    { Fixture f; Press(f, 'H');
      Check(u8"组字中 Shift+; 上屏+：", Press(f, VK_OEM_1, true), f.host.out, u8"好|：|"); }

    // ---- 组字编辑：退格只删缓冲、Enter 清空（原版行为）----
    { Fixture f; Press(f, 'H'); Press(f, 'C');
      bool handled = Press(f, VK_BACK);
      CheckTrue(u8"组字中退格被吃且缓冲剩 h", handled && f.kh.buffer() == "h");
      Check(u8"退格后空格上屏", Press(f, VK_SPACE), f.host.out, u8"好|"); }
    { Fixture f; CheckPassthrough(u8"非组字退格放行", Press(f, VK_BACK), f.host.out); }
    { Fixture f; Press(f, 'H');
      bool handled = Press(f, VK_RETURN);
      CheckTrue(u8"组字中 Enter 清空不上屏",
                handled && f.kh.buffer().empty() && f.host.out.empty()); }

    // ---- 翻页：每页 2 个时 = 翻到第二页，空格上屏第 3 候选 ----
    { Fixture f; f.settings.candidateCount = 2; Press(f, 'H');
      Press(f, VK_OEM_PLUS);
      Check(u8"= 翻页后空格上屏第3候选", Press(f, VK_SPACE), f.host.out, u8"豪|"); }

    // ---- 放行类：空闲数字、英文模式、中文标点关 ----
    { Fixture f; CheckPassthrough(u8"非组字数字放行", Press(f, '5'), f.host.out); }
    { Fixture f; f.kh.set_chinese_mode(false);
      CheckPassthrough(u8"英文模式 Shift+, 放行", Press(f, VK_OEM_COMMA, true), f.host.out); }
    { Fixture f; f.settings.chinesePunct = false;
      CheckPassthrough(u8"中文标点关时 Shift+, 放行", Press(f, VK_OEM_COMMA, true), f.host.out); }
    { Fixture f; f.settings.chinesePunct = false;
      CheckPassthrough(u8"中文标点关时 ; 放行", Press(f, VK_OEM_1), f.host.out); }

    // ---- Ctrl+. 切中文标点后，Shift+, 改为放行 ----
    { Fixture f;
      Press(f, VK_OEM_PERIOD, false, true); // Ctrl+.
      CheckTrue(u8"Ctrl+. 关掉中文标点", !f.settings.chinesePunct);
      CheckPassthrough(u8"关标点后 Shift+, 放行", Press(f, VK_OEM_COMMA, true), f.host.out); }

    // ---- 全角模式：数字/空格出全角，Shift+数字仍走标点表 ----
    { Fixture f; f.kh.set_full_shape(true);
      Check(u8"全角数字 5 出５", Press(f, '5'), f.host.out, u8"５|"); }
    { Fixture f; f.kh.set_full_shape(true);
      Check(u8"全角空格出 U+3000", Press(f, VK_SPACE), f.host.out, u8"　|"); }
    { Fixture f; f.kh.set_full_shape(true);
      Check(u8"全角时 Shift+1 仍出！", Press(f, '1', true), f.host.out, u8"！|"); }

    // ---- Shift 点按切中/英；Shift+符号不误切 ----
    { Fixture f;
      f.kh.HandleKeyDown(VK_SHIFT, 0);
      f.kh.HandleKeyUp(VK_SHIFT, 0);
      CheckTrue(u8"Shift 点按切到英文", !f.kh.chinese_mode()); }
    { Fixture f; Press(f, VK_OEM_COMMA, true);
      CheckTrue(u8"Shift+, 后仍是中文模式", f.kh.chinese_mode()); }

    std::printf("%s %d/%d 通过\n", g_fails ? "FAIL" : "ALL PASS",
                g_total - g_fails, g_total);
    return g_fails ? 1 : 0;
}

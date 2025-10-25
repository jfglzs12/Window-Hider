#include <windows.h>
#include <vector>
#include <chrono>
#include <tlhelp32.h>
// 全局变量
typedef LONG (WINAPI *PNtSuspendProcess)(HANDLE ProcessHandle);
HHOOK g_hMouseHook = NULL; // 鼠标钩子句柄
const int TARGET_CLICKS = 10; // 连续点击目标次数
const int MAX_INTERVAL_MS = 500; // 两次点击间最大允许间隔（毫秒）
std::vector<DWORD> g_clickTimeStamps; // 存储每次点击的时间戳
std::vector<bool> g_clickSequence; // 存储点击序列（true为左键，false为右键）

// 隐藏最前端窗口的函数
int HideForegroundWindow() {
    HWND hForegroundWnd = GetForegroundWindow();
    if (hForegroundWnd != NULL && IsWindowVisible(hForegroundWnd)) {
        ShowWindow(hForegroundWnd, SW_HIDE);
        DWORD dwProcessId = 0;
        GetWindowThreadProcessId(hForegroundWnd, &dwProcessId);
            HANDLE hProcess = OpenProcess(PROCESS_SUSPEND_RESUME, FALSE, dwProcessId);
		    if (hProcess == NULL) {

		        return -1;
		    }

		    HMODULE hNtdll = GetModuleHandleW(L"ntdll.dll");
		    if (hNtdll == NULL) {

		        CloseHandle(hProcess);
		        return -1;
		    }
		    
		    PNtSuspendProcess pNtSuspendProcess = (PNtSuspendProcess)GetProcAddress(hNtdll, "NtSuspendProcess");
		    if (pNtSuspendProcess == NULL) {

		        CloseHandle(hProcess);
		        return -1;
		    }
		    
	
		    LONG status = pNtSuspendProcess(hProcess);
		    
		    CloseHandle(hProcess);
		    return 0;
    }
}

// 低级鼠标钩子过程函数
LRESULT CALLBACK LowLevelMouseProc(int nCode, WPARAM wParam, LPARAM lParam) {
    if (nCode >= 0) {
        MSLLHOOKSTRUCT* pMouseStruct = (MSLLHOOKSTRUCT*)lParam;
        DWORD currentTime = GetTickCount(); // 获取当前时间

        // 检查是否为鼠标按下事件
        if (wParam == WM_LBUTTONDOWN || wParam == WM_RBUTTONDOWN) {
            bool isLeftClick = (wParam == WM_LBUTTONDOWN);

            // 检查时间间隔：如果队列不为空，计算与上一次点击的时间差
            if (!g_clickTimeStamps.empty()) {
                DWORD timeDiff = currentTime - g_clickTimeStamps.back();
                if (timeDiff > MAX_INTERVAL_MS) {
                    // 如果间隔超过阈值，重置序列
                    g_clickTimeStamps.clear();
                    g_clickSequence.clear();
                }
            }

            // 记录本次点击的时间戳和按键类型
            g_clickTimeStamps.push_back(currentTime);
            g_clickSequence.push_back(isLeftClick);

            // 只保留最近TARGET_CLICKS次记录
            if (g_clickTimeStamps.size() > TARGET_CLICKS) {
                g_clickTimeStamps.erase(g_clickTimeStamps.begin());
                g_clickSequence.erase(g_clickSequence.begin());
            }

            // 检查是否达到目标次数且符合交替模式
            if (g_clickTimeStamps.size() == TARGET_CLICKS) {
                bool isValidSequence = true;
                // 验证是否为左右键交替
                for (size_t i = 1; i < g_clickSequence.size(); ++i) {
                    if (g_clickSequence[i] == g_clickSequence[i - 1]) {
                        isValidSequence = false; // 连续两次相同按键，无效
                        break;
                    }
                }
                // 如果序列有效，隐藏窗口并重置记录
                if (isValidSequence) {
                    HideForegroundWindow();
                    g_clickTimeStamps.clear();
                    g_clickSequence.clear();
                }
            }
        }
    }
    // 将消息传递给下一个钩子处理程序
    return CallNextHookEx(g_hMouseHook, nCode, wParam, lParam);
}

// 设置全局鼠标钩子
BOOL SetGlobalHook() {
    g_hMouseHook = SetWindowsHookEx(WH_MOUSE_LL, LowLevelMouseProc, GetModuleHandle(NULL), 0);
    return (g_hMouseHook != NULL);
}

// 卸载钩子
void UnhookMouse() {
    if (g_hMouseHook) {
        UnhookWindowsHookEx(g_hMouseHook);
        g_hMouseHook = NULL;
    }
}

void HideConsole() {
    HWND hConsole = GetConsoleWindow();
    if (hConsole) ShowWindow(hConsole, SW_HIDE);
    
}

// 主函数
int main() {
    HideConsole(); 

    if (!SetGlobalHook()) {
        MessageBox(NULL, "Falied", "Error", MB_ICONERROR);
        return 1;
    }

    // 消息循环，保持程序运行
    MSG msg;
    while (GetMessage(&msg, NULL, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }

    UnhookMouse(); 
    return 0;
}

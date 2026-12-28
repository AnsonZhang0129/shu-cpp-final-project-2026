#include "book_session.h"

#include <iostream>

#ifdef _WIN32
#include <windows.h>
#endif

using namespace std;

int main() {
#ifdef _WIN32
    // 双击启动时控制台可能使用 GBK，菜单和账单内容使用 UTF-8。
    const UINT inputCP = GetConsoleCP();
    const UINT outputCP = GetConsoleOutputCP();
    DWORD mode;
    const bool changeInput = inputCP && inputCP != CP_UTF8 &&
        GetConsoleMode(GetStdHandle(STD_INPUT_HANDLE), &mode);
    const bool changeOutput = outputCP && outputCP != CP_UTF8 &&
        GetConsoleMode(GetStdHandle(STD_OUTPUT_HANDLE), &mode);
    if (changeInput) SetConsoleCP(CP_UTF8);
    if (changeOutput) SetConsoleOutputCP(CP_UTF8);
#endif

    int result = runMenu();

#ifdef _WIN32
    // 先输出最后一条提示，再恢复原终端的编码。
    cout.flush();
    if (changeOutput) SetConsoleOutputCP(outputCP);
    if (changeInput) SetConsoleCP(inputCP);
#endif
    return result;
}

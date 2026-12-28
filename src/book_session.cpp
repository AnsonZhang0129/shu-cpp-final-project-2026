#include "book_session.h"
#ifdef _WIN32
#include <windows.h>
#endif

namespace {
// Windows 旧版 MinGW 的窄字符文件 API 使用系统代码页，控制台和浏览器使用 UTF-8。
bool preparePath(string& name, string& native, string& error) {
    if (name.size() >= 2 && name.front() == '"' && name.back() == '"')
        name = name.substr(1, name.size() - 2);
    if (name.empty() || name.find_first_of("\r\n\t") != string::npos ||
        name.find('\0') != string::npos) {
        error = "请输入有效的文件路径";
        return false;
    }
    native = name;
#ifdef _WIN32
    if (GetACP() != CP_UTF8) {
        int len = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, name.c_str(), -1, nullptr, 0);
        vector<wchar_t> wide(len);
        if (!len || !MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, name.c_str(), -1, wide.data(), len)) {
            error = "路径编码无效";
            return false;
        }
        BOOL lost = FALSE;
        vector<char> bytes(len * 4);
        if (!WideCharToMultiByte(CP_ACP, WC_NO_BEST_FIT_CHARS, wide.data(), -1,
                                 bytes.data(), int(bytes.size()), nullptr, &lost) || lost) {
            error = "系统代码页不支持此路径，请换用英文路径";
            return false;
        }
        native = bytes.data();
    }
#endif
    return true;
}
} // namespace

bool BookSession::open(const string& name, Ledger& ledger, string& error, int maxRows) {
    string next = name, native;
    if (!preparePath(next, native, error)) return false;
    Ledger pending;
    if (!loadLedger(native, pending, error)) return false;
    if (maxRows) {
        int count = 0;
        for (Node* p = pending.head; p; p = p->next) {
            if (++count > maxRows) {
                error = "超过图形界面容量，请使用终端打开";
                return false;
            }
        }
    }
    ledger.swapWith(pending);
    path = next;
    dirty = false;
    return true;
}

bool BookSession::save(const string& name, const Ledger& ledger, bool overwrite,
                       bool& needsConfirm, string& error) {
    needsConfirm = false;
    string next = name, native;
    if (!preparePath(next, native, error)) return false;
    bool exists = false;
    if (!pathExists(native, exists)) {
        error = "无法检查目标路径，请检查路径和权限";
        return false;
    }
    if (exists && next != path && !overwrite) {
        needsConfirm = true;
        error = "目标已存在，请确认是否覆盖";
        return false;
    }
    if (!saveLedger(native, ledger, error)) return false;
    path = next;
    dirty = false;
    return true;
}

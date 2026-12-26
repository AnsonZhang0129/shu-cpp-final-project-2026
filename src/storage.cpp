#include "common.h"

#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <set>
#include <sstream>
#include <utility>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#else
#include <sys/stat.h>
#include <unistd.h>
#endif

using namespace std;

namespace {

enum class PathState { missing, writableFile, protectedPath, unknown };

bool regularInput(const string& path) {
#ifdef _WIN32
    DWORD flags = GetFileAttributesA(path.c_str());
    return flags != INVALID_FILE_ATTRIBUTES && !(flags & FILE_ATTRIBUTE_DIRECTORY);
#else
    struct stat info;
    return stat(path.c_str(), &info) == 0 && S_ISREG(info.st_mode);
#endif
}

// 另存为提示与实际保存共用检查。目录、只读文件和符号链接都不能被替换。
PathState inspectPath(const string& path, unsigned& mode) {
    if (path.empty() || path.find('\0') != string::npos) return PathState::unknown;
#ifdef _WIN32
    (void)mode;
    DWORD flags = GetFileAttributesA(path.c_str());
    if (flags == INVALID_FILE_ATTRIBUTES) {
        DWORD code = GetLastError();
        return code == ERROR_FILE_NOT_FOUND || code == ERROR_PATH_NOT_FOUND
            ? PathState::missing : PathState::unknown;
    }
    if (flags & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_READONLY))
        return PathState::protectedPath;
#else
    struct stat info;
    if (lstat(path.c_str(), &info) != 0)
        return errno == ENOENT ? PathState::missing : PathState::unknown;
    mode = info.st_mode & 0777;
    if (!S_ISREG(info.st_mode) || !(mode & 0222) || access(path.c_str(), W_OK) != 0)
        return PathState::protectedPath;
#endif
    return PathState::writableFile;
}

// 在目标的同一目录创建唯一的临时文件，确保稍后能原子替换目标。
string temporaryName(const string& target) {
#ifdef _WIN32
    char full[MAX_PATH], name[MAX_PATH];
    char* basename = nullptr;
    DWORD count = GetFullPathNameA(target.c_str(), MAX_PATH, full, &basename);
    if (!count || count >= MAX_PATH || !basename) return {};
    *basename = '\0';
    return GetTempFileNameA(full, "bil", 0, name) ? string(name) : string();
#else
    size_t slash = target.find_last_of('/');
    string pattern = slash == string::npos ? "" : target.substr(0, slash + 1);
    pattern += ".bill-save-XXXXXX";
    vector<char> buffer(pattern.begin(), pattern.end());
    buffer.push_back('\0');
    int fd = mkstemp(buffer.data());
    if (fd < 0) return {};
    close(fd);
    return buffer.data();
#endif
}

bool replaceTarget(const string& temp, const string& target, PathState state, unsigned mode) {
#ifdef _WIN32
    (void)state;
    (void)mode;
    return MoveFileExA(temp.c_str(), target.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
#else
    if (state == PathState::writableFile && chmod(temp.c_str(), mode) != 0) return false;
    return rename(temp.c_str(), target.c_str()) == 0;
#endif
}

bool parseRow(const string& line, Bill& bill, string& error) {
    string fields[6];
    istringstream in(line);
    const auto tabs = count(line.begin(), line.end(), '\t');
    if (tabs > 5) { error = "制表符分隔的数据应有六列"; return false; }
    for (string& field : fields) {
        // 五个制表符表示标准 TSV，保留说明里的空格。
        if (tabs == 5) getline(in, field, '\t');
        else if (!(in >> field)) { error = "数据不足六列"; return false; }
    }
    string extra;
    long long cents;
    if (tabs < 5 && in >> extra) error = "数据超过六列，含空格的说明请用制表符分列";
    else if (!parseId(fields[0], bill.id)) error = "编号无效";
    else if (!parseMoney(fields[4], cents)) error = "金额无效";
    else {
        bill.date = fields[1];
        bill.category = fields[2];
        bill.item = fields[3];
        bill.amount = static_cast<double>(cents) / 100.0;
        bill.payType = fields[5];
        return true;
    }
    return false;
}

bool checkRecord(const Bill& bill, set<int>& ids, string& error) {
    if (!validBill(bill, error)) return false;
    if (ids.insert(bill.id).second) return true;
    error = "编号 " + to_string(bill.id) + " 重复";
    return false;
}

}  // namespace

bool pathExists(const string& path, bool& exists) {
    unsigned mode = 0;
    PathState state = inspectPath(path, mode);
    if (state == PathState::unknown) return false;
    exists = state != PathState::missing;
    return true;
}

bool loadLedger(const string& path, Ledger& ledger, string& error) {
    error.clear();
    if (path.empty() || path.find('\0') != string::npos) { error = "文件路径无效"; return false; }
    if (!regularInput(path)) { error = "无法读取该路径，请选择已有的数据文件"; return false; }
    ifstream input(path, ios::binary);
    if (!input) { error = "无法打开数据文件"; return false; }
    Ledger pending;
    set<int> ids;
    string line;
    size_t number = 0;
    while (getline(input, line)) {
        ++number;
        if (number == 1 && line.compare(0, 3, "\xef\xbb\xbf") == 0) line.erase(0, 3);
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.find_first_not_of(" \t") == string::npos) continue;
        Bill bill;
        if (!parseRow(line, bill, error) || !checkRecord(bill, ids, error)) {
            error = "第 " + to_string(number) + " 行：" + error;
            return false;
        }
        pending.append(bill);
    }
    if (input.bad() || !input.eof()) {
        error = "第 " + to_string(number + 1) + " 行：读取数据文件失败";
        return false;
    }
    ledger.swapWith(pending);
    return true;
}

bool saveLedger(const string& path, const Ledger& ledger, string& error) {
    error.clear();
    unsigned mode = 0;
    PathState state = inspectPath(path, mode);
    if (state == PathState::protectedPath || state == PathState::unknown) {
        error = "目标不可写，请检查是否为只读文件、目录或符号链接";
        return false;
    }
    string temp = temporaryName(path);
    if (temp.empty()) { error = "无法在目标目录创建临时文件"; return false; }

    ofstream out(temp, ios::binary);
    set<int> ids;
    for (const Node* node = ledger.head; node && out; node = node->next) {
        const Bill& bill = node->bill;
        if (!checkRecord(bill, ids, error)) break;
        out << bill.id << '\t' << bill.date << '\t' << bill.category << '\t'
            << bill.item << '\t' << moneyText(toCents(bill.amount)) << '\t' << bill.payType << '\n';
    }
    out.close();  // 缓冲区写满或磁盘空间不足时，关闭文件也可能报错。
    if (error.empty() && !out) error = "数据未能完整写入临时文件";
    if (error.empty() && !replaceTarget(temp, path, state, mode)) error = "未能将新数据写回目标文件";
    if (error.empty()) return true;
    remove(temp.c_str());
    return false;
}

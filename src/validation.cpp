#include "common.h"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <limits>
#include <sstream>

using namespace std;

const vector<string> categories = {"餐饮", "交通", "学习", "娱乐", "其他"};
const vector<string> payTypes = {"微信", "支付宝", "校园卡", "现金", "其他"};

namespace {

const int maxWholeYuan = 99999999;

bool isDigit(char ch) {
    return ch >= '0' && ch <= '9';
}

// 读取固定宽度的日期字段，不接受只有部分字符是数字的输入。
int datePart(const string& text, size_t start, size_t length) {
    int value = 0;
    for (size_t i = start; i < start + length; ++i) {
        if (!isDigit(text[i])) return -1;
        value = value * 10 + (text[i] - '0');
    }
    return value;
}

}  // namespace

// 同一套检查用于键盘录入和文件读取，避免存出下一次读不回来的说明。
bool validItem(const string& item) {
    bool hasText = false;
    for (size_t i = 0; i < item.size();) {
        const unsigned char first = static_cast<unsigned char>(item[i++]);
        if (first < 0x80) {
            if (first < 0x20 || first == 0x7f) return false;
            if (first != ' ') hasText = true;
            continue;
        }
        if (first < 0xc2 || first > 0xf4) return false;
        const unsigned following = first < 0xe0 ? 1 : (first < 0xf0 ? 2 : 3);
        unsigned code = first & (0x7fU >> (following + 1));
        if (item.size() - i < following) return false;
        for (unsigned j = 0; j < following; ++j) {
            const unsigned char next = static_cast<unsigned char>(item[i++]);
            if ((next & 0xc0) != 0x80) return false;
            code = (code << 6) | (next & 0x3f);
        }
        // UTF-8 不接受过长编码、代理码位和超出 Unicode 范围的码点。
        if ((following == 2 && code < 0x800) || (following == 3 && code < 0x10000) ||
            (code >= 0xd800 && code <= 0xdfff) || code > 0x10ffff ||
            (code >= 0x80 && code <= 0x9f)) return false;
        if (code == 0x2028 || code == 0x2029) return false; // 行分隔符、段分隔符
        const bool space = code == 0xa0 || code == 0x1680 ||
            (code >= 0x2000 && code <= 0x200a) || code == 0x202f ||
            code == 0x205f || code == 0x3000;
        if (!space) hasText = true;
    }
    return hasText;
}

bool parseId(const string& text, int& value) {
    int result = 0;
    for (char ch : text) {
        if (!isDigit(ch)) return false;
        int digit = ch - '0';
        if (result > (numeric_limits<int>::max() - digit) / 10) return false;
        result = result * 10 + digit;
    }
    if (result == 0) return false;
    value = result;
    return true;
}

// 按十进制字符解析到“分”，防止 1.005 之类的输入被悄悄四舍五入。
bool parseMoney(const string& text, long long& cents) {
    if (text.empty() || !isDigit(text[0])) return false;
    int whole = 0;
    size_t pos = 0;
    while (pos < text.size() && isDigit(text[pos])) {
        const int digit = text[pos++] - '0';
        if (whole > (maxWholeYuan - digit) / 10) return false;
        whole = whole * 10 + digit;
    }
    int fraction = 0;
    if (pos < text.size()) {
        if (text[pos++] != '.') return false;
        const size_t decimals = text.size() - pos;
        if (decimals == 0 || decimals > 2) return false;
        for (; pos < text.size(); ++pos) {
            if (!isDigit(text[pos])) return false;
            fraction = fraction * 10 + (text[pos] - '0');
        }
        if (decimals == 1) fraction *= 10;
    }
    cents = static_cast<long long>(whole) * 100 + fraction;
    return true;
}

long long toCents(double amount) {
    return llround(amount * 100.0);
}

string moneyText(long long cents) {
    ostringstream out;
    if (cents < 0) out << '-';
    // 先除后取绝对值，即使是最小的有符号整数也能安全格式化。
    const long long yuan = cents / 100;
    const int fraction = static_cast<int>(cents % 100);
    out << (yuan < 0 ? -yuan : yuan) << '.'
        << setfill('0') << setw(2) << (fraction < 0 ? -fraction : fraction);
    return out.str();
}

bool validMonth(const string& month) {
    if (month.size() != 7 || month[4] != '-') return false;
    const int year = datePart(month, 0, 4);
    const int number = datePart(month, 5, 2);
    return year >= 1 && number >= 1 && number <= 12;
}

bool validDate(const string& date) {
    if (date.size() != 10 || date[7] != '-' || !validMonth(date.substr(0, 7))) return false;
    const int year = datePart(date, 0, 4);
    const int month = datePart(date, 5, 2);
    const int day = datePart(date, 8, 2);
    const int days[] = {31,28,31,30,31,30,31,31,30,31,30,31};
    const bool leap = year % 400 == 0 || (year % 4 == 0 && year % 100 != 0);
    const int lastDay = days[month - 1] + (month == 2 && leap ? 1 : 0);
    return day >= 1 && day <= lastDay;
}

bool validBill(const Bill& bill, string& error) {
    if (bill.id <= 0) error = "编号必须是正整数";
    else if (!validDate(bill.date)) error = "日期无效，请按 YYYY-MM-DD 输入真实日期";
    else if (find(categories.begin(), categories.end(), bill.category) == categories.end())
        error = "未知的消费类别";
    else if (!validItem(bill.item)) error = "消费说明应是有效的 UTF-8 文本，不能全为空白或含控制字符";
    else if (!isfinite(bill.amount) || bill.amount <= 0 || bill.amount > maxWholeYuan + 0.99)
        error = "金额应在 0.01 到 99999999.99 元之间";
    // 文本小数位由 parseMoney 检查。这里允许元和分换算时的浮点舍入误差。
    else if (fabs(bill.amount - toCents(bill.amount) / 100.0) >
             numeric_limits<double>::epsilon() * bill.amount)
        error = "金额最多保留两位小数";
    else if (find(payTypes.begin(), payTypes.end(), bill.payType) == payTypes.end())
        error = "未知的支付方式";
    else {
        error.clear();
        return true;
    }
    return false;
}

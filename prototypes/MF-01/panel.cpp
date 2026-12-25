#include "panel.h"
#include <iostream>
#include <algorithm>
#include <sstream>
#include <iomanip>
#ifdef __APPLE__
#include <screen.inc>
#else
#include "screen.inc"
#endif
using namespace std;

namespace {
string number(int n) { ostringstream out; out << n; return out.str(); }

// 演示日固定，避免过几个月打开时凭条上的日期和剩余天数对不上。
const Bill samples[] = {
 {1,"2026-12-07","餐饮","食堂午饭",18.50,"校园卡"},
 {2,"2026-12-01","交通","地铁通勤",4,"微信"},
 {3,"2026-12-02","学习","C++ 习题册",39.90,"支付宝"},
 {4,"2026-12-07","餐饮","食堂晚饭",18.50,"校园卡"},
 {5,"2026-12-12","娱乐","校园电影",32,"微信"},
 {6,"2026-12-15","其他","洗衣费",6,"支付宝"},
 {7,"2026-11-29","学习","打印讲义",12.80,"校园卡"},
 {8,"2026-11-30","交通","公交车票",2,"现金"},
 {9,"2027-01-01","餐饮","早饭",8,"校园卡"},
 {10,"2026-12-19","学习","数据结构书",39.90,"微信"}
};

// 金额与图表计算集中在 C++。只读视图不移动节点，也不改变账本顺序。
struct Month : SpendingStats {
    vector<const Bill*> rows;
    long long past=0, limit=0;
    long long dayTotals[31] = {};
    int days=31, done=0;
    long long dailyFor(long long spent) const {
        return days > done && limit > spent ? (limit-spent)/(days-done) : 0;
    }
    long long daily() const { return dailyFor(total); }
};
// 以演示基准日计剩余天数，包含当天。未产生账单的月份也可试算。
void calendar(Month& m, const string& month, const string& date) {
    while (!validDate(month + "-" + number(m.days))) --m.days;
    if (month < date.substr(0, 7)) m.done = m.days;
    if (month == date.substr(0, 7)) m.done = atoi(date.substr(8).c_str()) - 1;
}
typedef map<string,Month> Months;
Months view(const Panel& p) {
    Months months;
    months[p.date.substr(0,7)];
    for(const auto& pair:p.budget) months[pair.first].limit=pair.second;
    for(const Node* n=p.ledger.head;n;n=n->next) {
        const Bill& b=n->bill;
        Month& m=months[b.date.substr(0,7)];
        m.rows.push_back(&b);
        long long value=toCents(b.amount);
        m.add(b);  // 同终端逐笔汇总，原型最多 500 笔。
        m.dayTotals[atoi(b.date.substr(8).c_str()) - 1] += value;
        if (b.date<=p.date) m.past+=value;
    }
    for(auto& pair:months) calendar(pair.second, pair.first, p.date);
    return months;
}

// 保持分母为正。原型最多 500 条，金额上限沿用小组的校验，乘法在 64 位内。
long long ratio(long long value,long long all) {
    return all ? (value*10000+all/2)/all : 0;
}

string quote(const string& raw) {
    ostringstream out;
    out << '"';
    for(unsigned char c:raw) {
        if(c=='"' || c=='\\') out << '\\' << c;
        else if(c<32 || c=='<' || c=='>' || c=='&')
            out << "\\u00" << hex << setw(2) << setfill('0') << int(c);
        else out << c;
    }
    out << '"';
    return out.str();
}
string options(const vector<string>& v) {
    string s="[";
    for(const string& x:v) { if(s.size()>1) s+=","; s+=quote(x); }
    return s+"]";
}
// 用账单编号表示节点，不把内存地址交给界面。
string nodeId(const Node* node) {
    if (!node) return "null";
    return number(node->bill.id);
}
void writeChain(ostringstream& out, const Ledger& ledger) {
    out << ",\"chain\":{\"head\":" << nodeId(ledger.head)
        << ",\"tail\":" << nodeId(ledger.tail) << ",\"nodes\":[";
    for (const Node* p = ledger.head; p; p = p->next) {
        if (p != ledger.head) out << ",";
        out << "{\"id\":" << p->bill.id << ",\"next\":" << nodeId(p->next) << "}";
    }
    out << "]}";
}

string statusText(BudgetState state) {
    switch (state) {
        case BudgetState::Normal: return "正常";
        case BudgetState::Warning: return "超过 80%";
        case BudgetState::UsedUp: return "已用完";
        case BudgetState::Over: return "已超支";
        default: return "未设置";
    }
}

void writeIds(ostringstream& out, const vector<const Bill*>& rows) {
    out << "[";
    for (size_t i=0; i<rows.size(); ++i) {
        if (i) out << ",";
        out << rows[i]->id;
    }
    out << "]";
}

// 日期↓、金额↓只排序列表副本。原列表为倒序录入，同一天或同价时保留该顺序。
void writeSortedIds(ostringstream& out, const vector<const Bill*>& rows, SortField field) {
    Ledger copy;
    for (size_t i=rows.size(); i>0; --i) copy.append(*rows[i-1]);
    sortBills(copy, field, false);
    vector<const Bill*> sorted;
    for (const Node* p=copy.head; p; p=p->next) sorted.push_back(&p->bill);
    writeIds(out, sorted);
}

// 将原版单个搜索框的内容交给组内的查询函数，默认范围是旋钮所指月份。
string search(const Ledger& ledger, string month, string key, const string& order, string& result) {
    QueryMode mode=ByKeyword;
    string upper;
    if (key.find_first_not_of("0123456789")==string::npos) mode=ById;
    else if ((key.size()==6 || key.size()==7) && key[4]=='-' &&
             key.find_first_not_of("0123456789")==4) {
        month=key;
        mode=ByMonth;
    } else if (find(categories.begin(),categories.end(),key)!=categories.end()) mode=ByCategory;
    else if (find(payTypes.begin(),payTypes.end(),key)!=payTypes.end()) mode=ByPayment;
    else {
        // 例如 10~20，包含 10 元和 20 元。
        size_t pos=key.find('~');
        if (pos!=string::npos && key.find_first_not_of("0123456789.~")==string::npos) {
            upper=key.substr(pos+1);
            key=key.substr(0,pos);
            mode=ByAmount;
        }
    }
    vector<const Bill*> rows;
    string error;
    if (!queryBills(ledger,mode,key,upper,rows,error,true)) return error;
    vector<const Bill*> shown;
    for (const Bill* b : rows)
        if (b->date.substr(0,7)==month) shown.push_back(b);

    ostringstream out;
    out << "{\"ids\":";
    if (order=="1" || order=="2") {
        writeSortedIds(out,shown,order=="1" ? SortField::Date : SortField::Amount);
    } else {
        if (order=="0") reverse(shown.begin(),shown.end());
        writeIds(out,shown);
    }
    out << "}";
    result=out.str();
    return "";
}

string monthJson(const Month& m) {
    ostringstream o;
    const BudgetResult budget = evaluateBudget(m.total, m.limit);
    o << "{\"days\":" << m.days << ",\"done\":" << m.done
      << ",\"progress\":" << ratio(m.done,m.days) << ",\"used\":" << ratio(m.total,m.limit)
      << ",\"actual\":" << ratio(m.past,m.limit) << ",\"status\":" << quote(statusText(budget.state))
      << ",\"total\":" << quote(moneyText(m.total))
      << ",\"remaining\":" << quote(moneyText(budget.remaining))
      << ",\"limit\":" << quote(moneyText(m.limit))
      << ",\"past\":" << quote(moneyText(m.past)) << ",\"future\":" << quote(moneyText(m.total-m.past))
      << ",\"daily\":" << (m.limit && m.days>m.done && m.total<=m.limit?quote(moneyText(m.daily())):"null")
      << ",\"timeline\":[";
    long long spent = 0;
    for (int i=0; i<m.days; ++i) {
        if (i) o << ",";
        spent += m.dayTotals[i];
        o << "[" << m.dayTotals[i] << "," << spent << ",";
        if (m.limit) o << evaluateBudget(spent,m.limit).remaining;
        else o << "null";
        o << "," << ratio(spent,m.limit) << "]";
    }
    o << "],\"byDate\":";
    writeSortedIds(o, m.rows, SortField::Date);
    o << ",\"byAmount\":";
    writeSortedIds(o, m.rows, SortField::Amount);
    o << ",\"cats\":[";
    for(size_t i=0;i<categories.size();++i) {
        const string& name=categories[i];
        const long long value=m.byCategory.count(name)?m.byCategory.at(name):0;
        if(i) o << ",";
        o << "[" << quote(name) << "," << quote(moneyText(value)) << "," << quote(ratioText(value,m.total)) << ",[";
        for(int day=1;day<=m.days;++day) {
            long long sum=0;
            for(const Bill* b:m.rows)
                if(b->category==name && atoi(b->date.substr(8).c_str())==day) sum+=toCents(b->amount);
            if(day>1) o << ",";
            o << sum;
        }
        o << "]]";
    }
    o << "],\"rows\":[";
    bool first=true;
    for(const Bill* b:m.rows) {
        if(!first) o << ",";
        first=false;
        o << "{\"id\":" << b->id << ",\"date\":" << quote(b->date)
          << ",\"cat\":" << quote(b->category) << ",\"item\":" << quote(b->item)
          << ",\"pay\":" << quote(b->payType) << ",\"amount\":" << quote(moneyText(toCents(b->amount))) << "}";
    }
    o << "]}";
    return o.str();
}

// 只试算目标月份，不修改节点。修改同月记录时先扣掉原金额。
string previewJson(const Panel& panel, const string& date, const string& amount,
                   const Bill* edited) {
    if (!validDate(date)) return "{\"kind\":\"badDate\"}";
    const string ym = date.substr(0,7);
    long long cents = 0;
    if (!amount.empty() && (!parseMoney(amount,cents) || cents == 0))
        return "{\"kind\":\"invalid\",\"ym\":" + quote(ym) + "}";

    Month m;
    calendar(m, ym, panel.date);
    summarize(panel.ledger, ym, m);
    if (panel.budget.count(ym)) m.limit = panel.budget.at(ym);
    const int days = m.days - m.done;
    const bool cross = edited && edited->date.substr(0,7) != ym;
    const long long removed = edited && !cross ? toCents(edited->amount) : 0;
    const long long oldTotal = m.total;
    const long long next = amount.empty() ? m.total : m.total - removed + cents;
    const BudgetResult before = evaluateBudget(m.total, m.limit);
    const BudgetResult after = evaluateBudget(next, m.limit);
    const bool hadDaily = days && m.limit && before.remaining >= 0;
    const bool hasDaily = days && m.limit && after.remaining >= 0;
    const long long oldDaily = m.daily();
    const long long newDaily = m.dailyFor(next);
    ostringstream out;
    out << boolalpha << "{\"kind\":" << quote(amount.empty() ? "idle" : "ok")
        << ",\"ym\":" << quote(ym) << ",\"baseYm\":" << quote(panel.date.substr(0,7))
        << ",\"isFuture\":" << (date > panel.date) << ",\"isCrossMonth\":" << cross
        << ",\"unchanged\":" << (edited && !cross && removed == cents)
        << ",\"isEmptyMonth\":" << (m.count == 0) << ",\"remDays\":" << days
        << ",\"limit\":" << m.limit << ",\"oldTotal\":" << oldTotal
        << ",\"newTotal\":" << next << ",\"oldRem\":" << before.remaining
        << ",\"newRem\":" << after.remaining << ",\"oldDaily\":";
    if (hadDaily) out << oldDaily; else out << "null";
    out << ",\"newDaily\":";
    if (hasDaily) out << newDaily; else out << "null";
    out << ",\"deltaDaily\":";
    if (hadDaily && hasDaily) out << newDaily-oldDaily; else out << "null";
    out << ",\"oldUsage\":" << quote(before.usage) << ",\"newUsage\":" << quote(after.usage)
        << ",\"newUsed\":" << ratio(next,m.limit) << ",\"state\":" << quote(statusText(after.state))
        << ",\"warn80\":" << (after.state == BudgetState::Warning) << "}";
    return out.str();
}
} // namespace

Panel::Panel():revision(0),date("2026-12-18") {
    budget["2026-12"]=120000;
    string error;
    for(const Bill& bill:samples) addBill(ledger,bill,error);
}
string Panel::data(const string& onlyMonth) const {
    ostringstream o;
    o << "{\"rev\":" << revision << ",\"date\":" << quote(date)
      << ",\"categories\":" << options(categories) << ",\"payments\":" << options(payTypes) << ",\"months\":{";
    int count=0;
    bool first=true;
    for(const auto& pair:view(*this)) {
        if(!onlyMonth.empty() && pair.first!=onlyMonth) continue;
        if(!first) o << ",";
        first=false;
        count+=pair.second.rows.size();
        o << quote(pair.first) << ":" << monthJson(pair.second);
    }
    o << "},\"count\":" << count;
    // 单月报告不能携带其他月份的编号或指针关系。
    if (onlyMonth.empty()) {
        writeChain(o, ledger);
        o << animation;
    }
    o << "}";
    return o.str();
}
string Panel::page(bool live,const string& onlyMonth) const {
    string html=screenHtml;
    string marker="/*MF_DATA*/";
    html.replace(html.find(marker),marker.size(),string("const live=")+(live?"true":"false")+", initial="+data(onlyMonth)+";");
    return html;
}

// 界面只解释按键和表单，查重、校验、增删改仍走组内原函数。
// 一次请求只接受一条命令。版本号阻止两个窗口互相覆盖。
string Panel::command(const string& input, string* result) {
    if (result) result->clear();
    istringstream stream(input);
    vector<string> f;
    string field;
    while(getline(stream,field,'\t')) f.push_back(field);
    if(f.size()<3 || f[0]!=number(revision)) return "窗口已过期，请刷新页面后重试。";
    string error;
    long long value=0;
    int id=0;
    // 只读请求直接返回查询编号或试算值，不改变修订号、凭条或未保存状态。
    if (result && f[1]=="query" && f.size()==5 && validMonth(f[2])) {
        if (f[4]!="0" && f[4]!="1" && f[4]!="2" && f[4]!="chain") return "排序方式无效。";
        return search(ledger,f[2],f[3],f[4],*result);
    }
    if (result && f[1]=="preview" && f.size()==5) {
        const Bill* edited = nullptr;
        if (f[4]!="0") {
            if (!parseId(f[4],id) || !(edited=findBill(ledger,id))) return "未找到账单。";
        }
        *result = previewJson(*this, f[2], f[3], edited);
        return "";
    }
    if(f[1]=="budget" && f.size()==4 && validMonth(f[2])) {
        if(!parseMoney(f[3],value) || value<=0) return "预算须大于零，最多两位小数。";
        budget[f[2]]=value;
    } else if (f[1]=="sort") {
        // 兼容旧版重排按钮。新界面显式传入字段和方向。
        if (f.size()==3 && f[2]=="amount") {
            if (sortByAmount(ledger)) ++revision;
        } else {
            int field;
            if (f.size()!=4 || !parseId(f[2],field) || field>3 ||
                (f[3]!="asc" && f[3]!="desc")) return "排序字段或方向无效。";
            if (sortBills(ledger, static_cast<SortField>(field), f[3]=="asc")) ++revision;
        }
        return "";
    } else if(!parseId(f[2],id)) return "请输入有效的正整数编号。";
    else if(f[1]=="delete" && f.size()==3) {
        if(!removeBill(ledger,id)) return "未找到账单。";
    } else if((f[1]=="add" || f[1]=="edit") && f.size()==8) {
        if(!parseMoney(f[6],value) || value<=0) return "金额须大于零，最多两位小数。";
        Bill b={id,f[3],f[4],f[5],value/100.0,f[7]};
        if(f[1]=="add") {
            size_t count=0;
            for(const auto& pair:view(*this)) count+=pair.second.rows.size();
            if(count>=500) return "演示版最多 500 笔。";
            Month old=view(*this)[b.date.substr(0,7)];
            if(!addBill(ledger,b,error)) return error;
            Month now=view(*this)[b.date.substr(0,7)];
            if(old.daily()>0){
                ostringstream out;
                out << ",\"delta\":" << quote(moneyText(old.daily()-now.daily()))
                    << ",\"level\":" << setprecision(12) << 100.0*now.daily()/old.daily()
                    << ",\"pit\":" << 100.0*max(0LL,old.daily()-value)/old.daily();
                animation=out.str();
            } else animation=",\"delta\":\"0.00\",\"level\":0,\"pit\":0";
        } else if(!updateBill(ledger,id,b,error)) return error;
    } else return "指令格式不正确。";
    ++revision;
    return "";
}

void Panel::terminal() {
    string commandText;
    while(cin) {
        Month m=view(*this)["2026-12"];
        int t=int((m.done*50+m.days/2)/m.days);
        int b=int(min(50LL,(m.total*50+m.limit/2)/m.limit));
        int a=int(min(50LL,(m.past*50+m.limit/2)/m.limit));
        cout << "\n MARGIN MF-01     /     2026-12-18     /     演示账本 · 仅内存\n"
             << string(76,'-') << "\n"
             << "   本月 " << m.rows.size() << " 笔   合计 CNY " << moneyText(m.total)
             << "   剩余日均 " << (m.total>m.limit?"已超支":moneyText(m.daily())) << "\n\n"
             << "   TIME   [" << string(t,'=') << string(50-t,'.') << "] " << ratioText(m.done,m.days) << "\n"
             << "   BUDGET [" << string(a,'#') << string(b-a,'/') << string(50-b,' ') << "] " << evaluateBudget(m.total,m.limit).usage << "\n"
             << "   # 截至基准日   / 未来日期记录   空白为剩余预算\n"
             << string(76,'-') << "\n"
             << "   1 浏览   2 新增   3 修改   4 删除   5 查询   6 排序   7 统计   8 预算   0 退出\n"
             << "   L 单链表查找演示   ·   9/10 文件待接入   ·   E 月报与实时预览请用图形界面。\n";
        if(!readLine(" > ",commandText)) break;
        if(commandText=="0") {
            string answer;
            if(!revision || !readLine("丢弃未保存的修改并退出？输入 1 确认：",answer) || answer=="1") break;
        } else if(commandText=="1") listBills(ledger);
        else if(commandText=="2") revision+=addMenu(ledger);
        else if(commandText=="3") revision+=editMenu(ledger);
        else if(commandText=="4") revision+=deleteMenu(ledger);
        else if(commandText=="5") queryMenu(ledger);
        else if(commandText=="6") revision+=sortMenu(ledger);
        else if(commandText=="L" || commandText=="l") {
            string s;
            int id;
            if (!readLine("查找编号：", s)) break;
            if (!parseId(s, id)) {
                cout << "请输入正整数编号。\n";
                continue;
            }
            int step = 0;
            const Node* p = ledger.head;
            cout << "从 head 开始，按 next 向后查找\n";
            while (p) {
                ++step;
                cout << "  " << step << "  #" << p->bill.id << "  " << p->bill.date;
                if (p->bill.id == id) {
                    cout << "  找到 " << p->bill.item << "\n";
                    break;
                }
                cout << "  -> " << (p->next ? "#" + nodeId(p->next) : "nullptr") << "\n";
                p = p->next;
            }
            if (!p) cout << "到达 nullptr，未找到 #" << id << "。\n";
        } else if(commandText=="7") statsMenu(ledger);
        else if(commandText=="8") budgetMenu(ledger);
        else cout << "请使用上方可用指令。\n";
    }
}

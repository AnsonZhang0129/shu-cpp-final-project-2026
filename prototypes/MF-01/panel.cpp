#include "panel.h"
#include <iostream>
#include <algorithm>
#include <sstream>
#include <iomanip>
#include "screen.inc"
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
struct Month {
    vector<const Bill*> rows;
    map<string,long long> category;
    long long total=0, past=0, limit=0;
    int days=31, done=0;
    long long daily() const {
        if (days==done || limit<=total) return 0;
        return (limit-total)/(days-done);
    }
};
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
        m.total+=value;
        m.category[b.category]+=value;
        if (b.date<=p.date) m.past+=value;
    }
    for(auto& pair:months) {
        Month& m=pair.second;
        while(!validDate(pair.first+"-"+number(m.days))) --m.days;
        if(pair.first<p.date.substr(0,7)) m.done=m.days;
        if(pair.first==p.date.substr(0,7)) m.done=atoi(p.date.substr(8).c_str())-1;
    }
    return months;
}

// 保持分母为正。原型最多 500 条，金额上限沿用小组的校验，乘法在 64 位内。
long long ratio(long long value,long long all) {
    return all ? (value*10000+all/2)/all : 0;
}
string pct(long long value,long long all) {return moneyText(ratio(value,all))+"%";}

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

string monthJson(const Month& m) {
    ostringstream o;
    const long long used=ratio(m.total,m.limit),actual=ratio(m.past,m.limit);
    string status=!m.limit?"未设置":m.total>m.limit?"已超支":m.total==m.limit?"已用完":
        m.total*5>m.limit*4?"超过 80%":"正常";
    o << "{\"days\":" << m.days << ",\"done\":" << m.done
      << ",\"progress\":" << ratio(m.done,m.days) << ",\"used\":" << used
      << ",\"actual\":" << actual << ",\"status\":" << quote(status)
      << ",\"remaining\":" << quote(moneyText(m.limit-m.total))
      << ",\"total\":" << quote(moneyText(m.total)) << ",\"limit\":" << quote(moneyText(m.limit))
      << ",\"past\":" << quote(moneyText(m.past)) << ",\"future\":" << quote(moneyText(m.total-m.past))
      << ",\"daily\":" << (m.limit && m.days>m.done && m.total<=m.limit?quote(moneyText(m.daily())):"null")
      << ",\"cats\":[";
    for(size_t i=0;i<categories.size();++i) {
        const string& name=categories[i];
        const long long value=m.category.count(name)?m.category.at(name):0;
        if(i) o << ",";
        o << "[" << quote(name) << "," << quote(moneyText(value)) << "," << quote(pct(value,m.total)) << ",[";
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
string Panel::command(const string& input) {
    istringstream stream(input);
    vector<string> f;
    string field;
    while(getline(stream,field,'\t')) f.push_back(field);
    if(f.size()<3 || f[0]!=number(revision)) return "窗口已过期，请刷新页面后重试。";
    string error;
    long long value=0;
    int id=0;
    if(f[1]=="budget" && f.size()==4 && validMonth(f[2])) {
        if(!parseMoney(f[3],value) || value<=0) return "预算须大于零，最多两位小数。";
        budget[f[2]]=value;
    } else if(f[1]=="sort" && f.size()==3 && f[2]=="amount") {
        // 直接复用组内按金额升序重排单链表的实现，保持同价相对顺序。
        if(sortByAmount(ledger)) ++revision;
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
             << "   TIME   [" << string(t,'=') << string(50-t,'.') << "] " << pct(m.done,m.days) << "\n"
             << "   BUDGET [" << string(a,'#') << string(b-a,'/') << string(50-b,' ') << "] " << pct(m.total,m.limit) << "\n"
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
        else if(commandText=="6") {
            if(sortByAmount(ledger)) {
                ++revision;
                cout << "已按金额升序排列。\n";
            } else if(ledger.head) {
                cout << "账单已按金额升序排列，顺序未变。\n";
            }
            listBills(ledger);
        } else if(commandText=="L" || commandText=="l") {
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

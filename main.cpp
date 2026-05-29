#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <algorithm>
#include <numeric>
#include <climits>

struct Token {
    enum Type { LBRACE, RBRACE, LBRACKET, RBRACKET, COLON, COMMA, STRING, NUMBER, TEND } type;
    std::string str;
    long long num;
};

static std::string readFile(const std::string& path) {
    std::ifstream f(path);
    if (!f) return "";
    std::ostringstream ss; ss << f.rdbuf();
    return ss.str();
}

static bool writeFile(const std::string& path, const std::string& content) {
    std::ofstream f(path);
    if (!f) return false;
    f << content;
    return true;
}

struct Lexer {
    const std::string& src;
    size_t pos;
    Lexer(const std::string& s) : src(s), pos(0) {}

    void skipWS() {
        while (pos < src.size() && (src[pos]==' '||src[pos]=='\n'||src[pos]=='\r'||src[pos]=='\t')) ++pos;
    }

    Token next() {
        skipWS();
        if (pos >= src.size()) return {Token::TEND, "", 0};
        char c = src[pos];
        if (c == '{') { ++pos; return {Token::LBRACE, "", 0}; }
        if (c == '}') { ++pos; return {Token::RBRACE, "", 0}; }
        if (c == '[') { ++pos; return {Token::LBRACKET, "", 0}; }
        if (c == ']') { ++pos; return {Token::RBRACKET, "", 0}; }
        if (c == ':') { ++pos; return {Token::COLON, "", 0}; }
        if (c == ',') { ++pos; return {Token::COMMA, "", 0}; }
        if (c == '"') {
            ++pos;
            std::string s;
            while (pos < src.size() && src[pos] != '"') {
                if (src[pos] == '\\') ++pos;
                s += src[pos++];
            }
            ++pos;
            return {Token::STRING, s, 0};
        }
        if (c == '-' || isdigit(c)) {
            size_t start = pos;
            if (c == '-') ++pos;
            while (pos < src.size() && isdigit(src[pos])) ++pos;
            long long val = std::stoll(src.substr(start, pos - start));
            return {Token::NUMBER, "", val};
        }
        ++pos;
        return {Token::TEND, "", 0};
    }

    Token peek() {
        size_t save = pos;
        Token t = next();
        pos = save;
        return t;
    }

    void consume() { next(); }
};

struct Task {
    std::vector<std::pair<long long,long long>> wallet;
    long long amount;
    std::string strategy;
};

static std::vector<std::pair<long long,long long>> parsePairArray(Lexer& lex) {
    std::vector<std::pair<long long,long long>> result;
    while (true) {
        Token t = lex.peek();
        if (t.type == Token::RBRACKET) { lex.consume(); break; }
        if (t.type == Token::COMMA) { lex.consume(); continue; }
        lex.consume();
        Token a = lex.next();
        lex.consume();
        Token b = lex.next();
        lex.consume();
        result.push_back({a.num, b.num});
    }
    return result;
}

static std::vector<Task> parseTasks(const std::string& json) {
    Lexer lex(json);
    std::vector<Task> tasks;
    lex.consume();
    while (true) {
        Token t = lex.peek();
        if (t.type == Token::RBRACKET || t.type == Token::TEND) { lex.consume(); break; }
        if (t.type == Token::COMMA) { lex.consume(); continue; }
        lex.consume();
        Task task;
        for (int field = 0; field < 3; ++field) {
            if (lex.peek().type == Token::COMMA) lex.consume();
            Token key = lex.next();
            lex.consume();
            if (key.str == "wallet") {
                lex.consume();
                task.wallet = parsePairArray(lex);
            } else if (key.str == "amount") {
                task.amount = lex.next().num;
            } else if (key.str == "strategy") {
                task.strategy = lex.next().str;
            }
        }
        lex.consume();
        tasks.push_back(task);
    }
    return tasks;
}

struct Solver {
    int n;
    std::vector<long long> denom;
    std::vector<long long> avail;
    std::vector<long long> suffMax;
    std::vector<long long> result;

    void build(const std::vector<std::pair<long long,long long>>& wallet) {
        n = (int)wallet.size();
        denom.resize(n); avail.resize(n);
        for (int i = 0; i < n; ++i) { denom[i] = wallet[i].first; avail[i] = wallet[i].second; }
        suffMax.resize(n + 1, 0);
        for (int i = n - 1; i >= 0; --i)
            suffMax[i] = suffMax[i+1] + denom[i] * avail[i];
    }

    bool solve(int idx, long long rem) {
        if (rem == 0) {
            for (int i = idx; i < n; ++i) result[i] = 0;
            return true;
        }
        if (idx == n) return false;
        if (rem > suffMax[idx]) return false;
        if (rem < 0) return false;

        long long hi = std::min(avail[idx], rem / denom[idx]);
        for (long long c = hi; c >= 0; --c) {
            long long newrem = rem - c * denom[idx];
            if (newrem > suffMax[idx + 1]) continue;
            result[idx] = c;
            if (solve(idx + 1, newrem)) return true;
        }
        return false;
    }
};

static std::vector<std::pair<long long,long long>> solveMaxMin(
    std::vector<std::pair<long long,long long>> wallet,
    long long amount,
    bool maxMode)
{
    if (maxMode)
        std::sort(wallet.begin(), wallet.end(), [](auto& a, auto& b){ return a.first > b.first; });
    else
        std::sort(wallet.begin(), wallet.end());

    Solver s;
    s.build(wallet);
    s.result.resize(s.n, 0);

    if (!s.solve(0, amount)) return {};

    std::vector<std::pair<long long,long long>> res;
    for (int i = 0; i < s.n; ++i)
        if (s.result[i] > 0)
            res.push_back({wallet[i].first, s.result[i]});
    return res;
}

struct UniformSolver {
    int n;
    std::vector<long long> denom;
    std::vector<long long> avail;
    std::vector<long long> suffMaxExtra;
    std::vector<long long> capExtra;
    std::vector<int> order;
    std::vector<long long> result;

    void build(const std::vector<std::pair<long long,long long>>& wallet) {
        n = (int)wallet.size();
        denom.resize(n); avail.resize(n);
        for (int i = 0; i < n; ++i) { denom[i] = wallet[i].first; avail[i] = wallet[i].second; }
        order.resize(n);
        std::iota(order.begin(), order.end(), 0);
        std::sort(order.begin(), order.end(), [&](int a, int b){ return denom[a] > denom[b]; });
        capExtra.resize(n);
        suffMaxExtra.resize(n + 1);
    }

    void prepare(long long L, long long S) {
        for (int i = 0; i < n; ++i) {
            long long cap = std::min(avail[i] - L, S);
            if (cap < 0) cap = 0;
            capExtra[i] = cap;
        }
        suffMaxExtra[n] = 0;
        for (int k = n - 1; k >= 0; --k) {
            int i = order[k];
            suffMaxExtra[k] = suffMaxExtra[k+1] + capExtra[i] * denom[i];
        }
    }

    std::vector<long long> res_extra;

    bool solveExtra(int k, long long rem) {
        if (rem == 0) {
            for (int j = k; j < n; ++j) res_extra[order[j]] = 0;
            return true;
        }
        if (k == n) return false;
        if (rem < 0) return false;
        if (rem > suffMaxExtra[k]) return false;

        int i = order[k];
        long long hi = std::min(capExtra[i], rem / denom[i]);
        for (long long c = hi; c >= 0; --c) {
            long long newrem = rem - c * denom[i];
            if (newrem > suffMaxExtra[k+1]) continue;
            res_extra[i] = c;
            if (solveExtra(k + 1, newrem)) return true;
        }
        return false;
    }

    bool tryLS(long long L, long long S, long long amount) {
        for (int i = 0; i < n; ++i) if (avail[i] < L) return false;

        long long sumD = 0;
        for (int i = 0; i < n; ++i) sumD += denom[i];
        long long base = L * sumD;
        long long rem = amount - base;
        if (rem < 0) return false;

        prepare(L, S);
        if (rem > suffMaxExtra[0]) return false;

        res_extra.assign(n, 0);
        if (!solveExtra(0, rem)) return false;

        result.resize(n);
        for (int i = 0; i < n; ++i) result[i] = L + res_extra[i];
        return true;
    }
};

static std::vector<std::pair<long long,long long>> solveUniform(
    const std::vector<std::pair<long long,long long>>& wallet,
    long long amount)
{
    int n = (int)wallet.size();
    if (n == 0) return {};

    auto w = wallet;
    std::sort(w.begin(), w.end());

    UniformSolver us;
    us.build(w);

    long long sumD = 0;
    for (auto& p : w) sumD += p.first;

    long long minAvail = LLONG_MAX;
    for (auto& p : w) minAvail = std::min(minAvail, p.second);

    long long maxL = (sumD > 0) ? (amount / sumD) : 0;
    maxL = std::min(maxL, minAvail);

    long long maxAvail = 0;
    for (auto& p : w) maxAvail = std::max(maxAvail, p.second);

    for (long long S = 0; S <= maxAvail; ++S) {
        for (long long L = 0; L <= maxL; ++L) {
            if (us.tryLS(L, S, amount)) {
                std::vector<std::pair<long long,long long>> res;
                for (int i = 0; i < n; ++i)
                    if (us.result[i] > 0)
                        res.push_back({w[i].first, us.result[i]});
                return res;
            }
        }
        if (sumD == 0) break;
    }
    return {};
}

static std::vector<std::pair<long long,long long>> solve(const Task& task) {
    if (task.strategy == "MAX")
        return solveMaxMin(task.wallet, task.amount, true);
    else if (task.strategy == "MIN")
        return solveMaxMin(task.wallet, task.amount, false);
    else
        return solveUniform(task.wallet, task.amount);
}

static std::string toJson(const std::vector<std::vector<std::pair<long long,long long>>>& results) {
    std::ostringstream out;
    out << "[\n";
    for (size_t i = 0; i < results.size(); ++i) {
        out << "  {\n    \"dispense\": [";
        const auto& r = results[i];
        for (size_t j = 0; j < r.size(); ++j) {
            out << "[" << r[j].first << ", " << r[j].second << "]";
            if (j + 1 < r.size()) out << ", ";
        }
        out << "]\n  }";
        if (i + 1 < results.size()) out << ",";
        out << "\n";
    }
    out << "]\n";
    return out.str();
}

int main() {
    std::string json = readFile("input.json");
    if (json.empty()) {
        std::cerr << "Cannot read input.json\n";
        return 1;
    }

    auto tasks = parseTasks(json);
    std::vector<std::vector<std::pair<long long,long long>>> results;
    for (auto& t : tasks) {
        results.push_back(solve(t));
    }

    std::string output = toJson(results);
    if (!writeFile("output.json", output)) {
        std::cerr << "Cannot write output.json\n";
        return 1;
    }
    return 0;
}

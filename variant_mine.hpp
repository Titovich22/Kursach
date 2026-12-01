#pragma once
#include <array>
#include <algorithm>
#include <cmath>
#include <iomanip>
#include <locale>
#include <regex>
#include <sstream>
#include <string>
#include <optional>
#include <stdexcept>

namespace TaskVariant {
inline constexpr double LIMIT = 1e12;
struct Input {
    double operating_inflows = 0, operating_outflows = 0;
    double investing_inflows = 0, investing_outflows = 0;
    double opening_balance = 0;
    std::string parse_error;
};
struct Output {
    double net_cash_flow = 0, closing_balance = 0;
    std::optional<double> sufficiency_ratio;
    std::string liquidity;
};
inline const std::array<std::string, 5> keys = {
    "operating_inflows", "operating_outflows", "investing_inflows",
    "investing_outflows", "opening_balance"};

// The accepted JSON contract is a flat object with exactly five numeric fields.
inline Input parse(const std::string& body) {
    Input in;
    const std::regex object(R"(^[ \t\r\n]*\{([\s\S]*)\}[ \t\r\n]*$)");
    const std::regex field(R"rx(^[ \t\r\n]*"([a-z_]+)"[ \t\r\n]*:[ \t\r\n]*(-?(?:0|[1-9][0-9]*)(?:\.[0-9]+)?(?:[eE][+-]?[0-9]+)?)[ \t\r\n]*(,|$))rx");
    std::smatch m;
    if (body.size() > 4096 || !std::regex_match(body,m,object)) {
        in.parse_error = "Expected a JSON object (max 4096 bytes)";
        return in;
    }
    std::string rest = m[1];
    std::array<double*,5> dest = {&in.operating_inflows, &in.operating_outflows,
        &in.investing_inflows, &in.investing_outflows, &in.opening_balance};
    std::array<bool,5> seen{};
    while (rest.find_first_not_of(" \t\r\n") != std::string::npos) {
        if (!std::regex_search(rest,m,field)) {
            in.parse_error = "Invalid numeric JSON field"; return in;
        }
        auto it = std::find(keys.begin(),keys.end(),m[1].str());
        if (it == keys.end()) { in.parse_error = "Unknown field"; return in; }
        size_t i = static_cast<size_t>(it-keys.begin());
        if (seen[i]) { in.parse_error = "Duplicate field: " + keys[i]; return in; }
        std::istringstream number(m[2].str()); number.imbue(std::locale::classic());
        if (!(number >> *dest[i]) || !std::isfinite(*dest[i])) {
            in.parse_error = "Invalid number: " + keys[i]; return in;
        }
        seen[i] = true;
        bool comma = m[3] == ",";
        rest = m.suffix().str();
        if (comma && rest.find_first_not_of(" \t\r\n") == std::string::npos) {
            in.parse_error = "Trailing comma"; return in;
        }
    }
    for (size_t i=0;i<seen.size();++i) if (!seen[i]) {
        in.parse_error = "Missing field: " + keys[i]; break;
    }
    return in;
}
inline std::string validate(const Input& in) {
    if (!in.parse_error.empty()) return in.parse_error;
    const std::array<double,5> v = {in.operating_inflows, in.operating_outflows,
        in.investing_inflows, in.investing_outflows, in.opening_balance};
    for (size_t i=0;i<v.size();++i) {
        const double lower = (i==2 || i==4) ? -LIMIT : 0;
        if (!std::isfinite(v[i]) || v[i]<lower || v[i]>LIMIT)
            return "Out of range: " + keys[i];
    }
    return "";
}
inline Output calculate(const Input& in) {
    Output out;
    double inflows = in.operating_inflows + in.investing_inflows;
    double payments = in.operating_outflows + in.investing_outflows;
    out.net_cash_flow = inflows - payments;
    out.closing_balance = in.opening_balance + out.net_cash_flow;
    if (payments > 0) out.sufficiency_ratio = inflows / payments;
    if (out.closing_balance < 0) out.liquidity = "deficit";
    else if (out.closing_balance == 0) out.liquidity = "zero_balance";
    else out.liquidity = "surplus";
    return out;
}
inline std::string fixed(double value, int precision=2) {
    std::ostringstream s; s.imbue(std::locale::classic());
    s << std::fixed << std::setprecision(precision) << value; return s.str();
}
inline std::string to_json(const Output& o) {
    return "{\"net_cash_flow\":\"Чистый денежный поток: " + fixed(o.net_cash_flow)
        + "\",\"closing_balance\":\"Сальдо на конец периода: " + fixed(o.closing_balance)
        + "\",\"sufficiency_ratio\":\"Коэффициент достаточности: "
        + (o.sufficiency_ratio ? fixed(*o.sufficiency_ratio) : "не определен")
        + "\",\"liquidity\":\"" + o.liquidity + "\"}";
}
} // namespace TaskVariant

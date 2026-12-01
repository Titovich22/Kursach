#pragma once
#include "variant_mine.hpp"
#include <vector>
namespace TaskVariant {
struct TestCase { std::string group, name; bool ok; };
inline std::vector<TestCase> run_tests() {
    auto body=[](std::string a,std::string b,std::string c,std::string d,std::string e){
        return "{\"operating_inflows\":"+a+",\"operating_outflows\":"+b+
            ",\"investing_inflows\":"+c+",\"investing_outflows\":"+d+",\"opening_balance\":"+e+"}";};
    auto good=[](const std::string& s){return validate(parse(s)).empty();};
    auto bad=[&](const std::string& s){return !good(s);};
    auto a=calculate(parse(body("500000","300000","200000","100000","50000")));
    auto b=calculate(parse(body("1000000","800000","300000","200000","100000")));
    auto z=calculate({0,0,0,0,0,{}});
    auto deficit=calculate({100,300,0,50,100,{}});
    auto zero=calculate({100,200,0,0,100,{}});
    auto neg=calculate({100,0,-200,0,50,{}});
    auto max=calculate({LIMIT,0,LIMIT,0,LIMIT,{}});
    return {
        {"correct","Example 1: net 300000",a.net_cash_flow==300000},
        {"correct","Example 1: closing 350000",a.closing_balance==350000},
        {"correct","Example 1: ratio 1.75",a.sufficiency_ratio && *a.sufficiency_ratio==1.75},
        {"correct","Example 2: 300000 / 400000 / 1.30",b.net_cash_flow==300000 && b.closing_balance==400000 && b.sufficiency_ratio && fixed(*b.sufficiency_ratio)=="1.30"},
        {"correct","Surplus",a.liquidity=="surplus"},
        {"correct","Deficit",deficit.closing_balance==-150 && deficit.liquidity=="deficit"},
        {"correct","Zero balance with payments",zero.liquidity=="zero_balance" && zero.sufficiency_ratio.has_value()},
        {"boundary","All zero / undefined ratio",good(body("0","0","0","0","0")) && !z.sufficiency_ratio && z.closing_balance==0},
        {"boundary","Signed investing inflow",good(body("100","0","-200","0","50")) && neg.net_cash_flow==-100},
        {"boundary","Maximum inputs",good(body("1e12","1e12","1e12","1e12","1e12")) && max.closing_balance==3e12},
        {"boundary","Minimum signed inputs",good(body("0","0","-1e12","0","-1e12"))},
        {"invalid","Negative operating inflow",bad(body("-1","0","0","0","0"))},
        {"invalid","Negative operating outflow",bad(body("0","-1","0","0","0"))},
        {"invalid","Negative investing outflow",bad(body("0","0","0","-1","0"))},
        {"invalid","Out of upper bound",bad(body("1000000000001","0","0","0","0"))},
        {"invalid","Out of lower bound",bad(body("0","0","-1000000000001","0","0")) && bad(body("0","0","0","0","-1000000000001"))},
        {"invalid","String instead of number",bad(body("\"1\"","0","0","0","0"))},
        {"invalid","Overflow and malformed JSON",bad(body("1e999","0","0","0","0")) && bad(body("01","0","0","0","0"))},
        {"incomplete","Missing and empty",bad("{}") && bad("") && bad("{\"operating_inflows\":1}")},
        {"invalid","Duplicate / trailing comma / extra field",bad("{\"operating_inflows\":1,\"operating_inflows\":2}") && bad("{\"operating_inflows\":1,}") && bad("{\"extra\":1}")}
    };
}
inline std::string tests_json() {
    auto t=run_tests(); int passed=0; std::string cases="[";
    for (size_t i=0;i<t.size();++i) {
        if (i) cases+=",";
        if (t[i].ok) ++passed;
        cases+="{\"tc_id\":"+std::to_string(i+1)+",\"group\":\""+t[i].group+
            "\",\"name\":\""+t[i].name+"\",\"status\":\""+(t[i].ok?"PASSED":"FAILED")+"\"}";
    }
    return "{\"module\":\"Variant 71\",\"total_tests\":"+std::to_string(t.size())+
        ",\"passed\":"+std::to_string(passed)+",\"failed\":"+std::to_string(t.size()-passed)+",\"test_cases\":"+cases+"]}";
}
}

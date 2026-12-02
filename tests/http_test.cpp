#include <boost/asio.hpp>
#include <boost/beast/core.hpp>
#include <boost/beast/http.hpp>
#include <boost/property_tree/json_parser.hpp>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>

namespace http = boost::beast::http;
namespace pt = boost::property_tree;
using boost::asio::ip::tcp;
struct Reply { unsigned status; pt::ptree json; };

Reply request(const std::string& port, const std::string& path, http::verb method,
              const std::string& body, const std::string& token) {
    boost::asio::io_context ctx;
    tcp::resolver resolver(ctx);
    tcp::socket socket(ctx);
    boost::asio::connect(socket, resolver.resolve("127.0.0.1", port));
    http::request<http::string_body> req(method, path, 11);
    req.set(http::field::host, "127.0.0.1:" + port);
    req.set(http::field::content_type, "application/json");
    req.set(http::field::connection, "close");
    if (!token.empty()) req.set(http::field::authorization, "Bearer " + token);
    req.body() = body;
    req.prepare_payload();
    http::write(socket, req);
    boost::beast::flat_buffer buffer;
    http::response<http::string_body> res;
    http::read(socket, buffer, res);
    pt::ptree data;
    std::istringstream input(res.body());
    pt::read_json(input, data);
    return {res.result_int(), std::move(data)};
}

int main(int argc, char** argv) {
    int passed = 0;
    auto check = [&](const std::string& name, bool ok) {
        if (!ok) throw std::runtime_error("FAIL | " + name);
        ++passed;
        std::cout << "PASS | " << name << '\n';
    };
    try {
        const std::string port = argc > 1 ? argv[1] : "8080";
        auto req = [&](const std::string& path, http::verb method = http::verb::get,
                       const std::string& body = {}, const std::string& token = {}) {
            return request(port, path, method, body, token);
        };
        const std::string api = "/api/v1.1";
        const auto calc = api + "/works/calc-individual";
        const auto hist = api + "/works/history-individual";
        const auto tests = api + "/admin/run-tests-individual";
        const auto login_path = api + "/auth/login";
        const auto post = http::verb::post, get = http::verb::get;
        const std::string body = R"({"operating_inflows":500000,"operating_outflows":300000,"investing_inflows":200000,"investing_outflows":100000,"opening_balance":50000})";
        auto login = [&](const std::string& name) {
            auto r = req(login_path, post, "{\"username\":\"" + name + "\",\"password\":\"" + name + "\"}");
            check("login " + name, r.status == 200 && !r.json.get<std::string>("token", "").empty());
            return r.json.get<std::string>("token");
        };
        check("health", req("/health").status == 200);
        check("guest calc", req(calc, post, body).status == 401);
        check("guest tests", req(tests).status == 401);
        check("bad password", req(login_path, post, R"({"username":"user1","password":"admin1"})").status == 401);
        const auto u = login("user1"), a = login("admin1"), o = login("owner1");
        check("user tests denied", req(tests, get, {}, u).status == 403);
        auto result = req(calc, post, body, u);
        check("valid calculation", result.status == 200);
        check("net cash flow", result.json.get<std::string>("net_cash_flow") == "Чистый денежный поток: 300000.00");
        check("closing balance", result.json.get<std::string>("closing_balance") == "Сальдо на конец периода: 350000.00");
        check("ratio", result.json.get<std::string>("sufficiency_ratio") == "Коэффициент достаточности: 1.75");
        const auto before = req(hist, get, {}, u);
        check("history contains result", before.status == 200 && !before.json.empty() && before.json.begin()->second.get_child("result") == result.json);
        auto invalid = body;
        invalid.replace(invalid.find("500000"), 6, "-1");
        check("invalid data rejected", req(calc, post, invalid, u).status == 400);
        auto after = req(hist, get, {}, u);
        check("invalid result not stored", after.status == 200 && after.json == before.json);
        const auto admin_hist = req(hist, get, {}, a);
        check("admin history isolated", admin_hist.status == 200 && admin_hist.json.empty() && admin_hist.json.data().empty());
        const auto admin_tests = req(tests, get, {}, a);
        check("admin tests", admin_tests.status == 200);
        check("admin suite passed", admin_tests.json.get<int>("passed") == 20 && admin_tests.json.get<int>("failed") == 0);
        check("owner tests", req(tests, get, {}, o).status == 200);
        check("logout", req(api + "/auth/logout", post, {}, u).status == 200);
        check("revoked token", req(hist, get, {}, u).status == 401);
        check("unknown route", req("/missing").status == 404);
        std::cout << passed << "/22 checks passed\n";
        return passed == 22 ? 0 : 1;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n' << passed << "/22 checks passed\n";
        return 1;
    }
}

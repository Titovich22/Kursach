#include "variant_tests.hpp"
#include <boost/beast/http.hpp>
#include <boost/beast/core.hpp>
#include <boost/asio.hpp>
#include <sqlite3.h>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <chrono>
#include <random>
#include <memory>
namespace http=boost::beast::http;
using boost::asio::ip::tcp;
using Req=http::request<http::string_body>;
using Res=http::response<http::string_body>;
using Clock=std::chrono::steady_clock;
struct Session {std::string user,role; Clock::time_point expiry;};
std::map<std::string,Session> sessions;
std::string quote(const std::string& s){std::string r="\"";for(unsigned char c:s){
    if(c=='"'||c=='\\'){r+='\\';r+=c;}else if(c<32){char b[7];std::snprintf(b,7,"\\u%04x",c);r+=b;}else r+=c;}return r+'"';}
std::string token(){std::random_device rd;std::ostringstream s;for(int i=0;i<8;i++)s<<std::hex<<std::setw(8)<<std::setfill('0')<<rd();return s.str();}
Session* auth(const Req& req){auto a=std::string(req[http::field::authorization]);if(a.rfind("Bearer ",0)!=0)return nullptr;
    auto i=sessions.find(a.substr(7));if(i==sessions.end())return nullptr;
    if(i->second.expiry<=Clock::now()){sessions.erase(i);return nullptr;}return &i->second;}
void sqlcheck(int rc,sqlite3* db){if(rc!=SQLITE_OK)throw std::runtime_error(sqlite3_errmsg(db));}
using Statement=std::unique_ptr<sqlite3_stmt,decltype(&sqlite3_finalize)>;
Statement prepare(sqlite3* db,const char* q){sqlite3_stmt* p=nullptr;sqlcheck(sqlite3_prepare_v2(db,q,-1,&p,nullptr),db);return Statement(p,sqlite3_finalize);}
void bind_text(sqlite3_stmt* s,int i,const std::string& v,sqlite3* db){sqlcheck(sqlite3_bind_text(s,i,v.c_str(),-1,SQLITE_TRANSIENT),db);}
Res response(const Req& req,http::status status,std::string body,std::string type="application/json; charset=utf-8"){
    Res res{status,req.version()};res.set(http::field::content_type,type);res.set(http::field::cache_control,"no-store");res.keep_alive(false);res.body()=std::move(body);res.prepare_payload();return res;}
Res handle(const Req& req,sqlite3* db){
    auto send=[&](http::status code,std::string b){return response(req,code,std::move(b));};
    auto err=[&](http::status code,std::string msg){return send(code,"{\"error\":"+quote(msg)+"}");};
    auto path=std::string(req.target()); auto method=req.method();
    const std::string api="/api/v1.1";
    if(method==http::verb::get && path=="/"){
        std::ifstream f("frontend/index.html");if(!f)return err(http::status::not_found,"Run server from project root");
        std::ostringstream s;s<<f.rdbuf();return response(req,http::status::ok,s.str(),"text/html; charset=utf-8");}
    if(method==http::verb::get && path=="/health")return send(http::status::ok,"{\"status\":\"ok\"}");
    if(method==http::verb::post && path==api+"/auth/login"){
        // Demo accounts only; passwords are identical to logins.
        static const std::regex login(R"rx(^\s*\{\s*"username"\s*:\s*"(user1|admin1|owner1)"\s*,\s*"password"\s*:\s*"(user1|admin1|owner1)"\s*\}\s*$)rx");
        std::smatch m;if(!std::regex_match(req.body(),m,login)||m[1]!=m[2])return err(http::status::unauthorized,"Invalid demo credentials");
        std::string name=m[1],role=name.substr(0,name.size()-1),t=token();sessions[t]={name,role,Clock::now()+std::chrono::seconds(300)};
        return send(http::status::ok,"{\"token\":"+quote(t)+",\"role\":"+quote(role)+"}");}
    bool calc=method==http::verb::post&&path==api+"/works/calc-individual";
    bool history=method==http::verb::get&&path==api+"/works/history-individual";
    bool tests=method==http::verb::get&&path==api+"/admin/run-tests-individual";
    bool logout=method==http::verb::post&&path==api+"/auth/logout";
    if(!(calc||history||tests||logout))return err(http::status::not_found,"Unknown endpoint");
    auto* s=auth(req);if(!s)return err(http::status::unauthorized,"Valid token required");
    if(logout){sessions.erase(std::string(req[http::field::authorization]).substr(7));return send(http::status::ok,"{\"status\":\"ok\"}");}
    if(tests){if(s->role=="user")return err(http::status::forbidden,"Admin or owner required");return send(http::status::ok,TaskVariant::tests_json());}
    if(calc){auto in=TaskVariant::parse(req.body());auto e=TaskVariant::validate(in);if(!e.empty())return err(http::status::bad_request,e);
        auto result=TaskVariant::to_json(TaskVariant::calculate(in));
        auto st=prepare(db,"INSERT INTO works(username,input_json,result_json) VALUES(?,?,?)");
        bind_text(st.get(),1,s->user,db);bind_text(st.get(),2,req.body(),db);bind_text(st.get(),3,result,db);
        if(sqlite3_step(st.get())!=SQLITE_DONE)throw std::runtime_error(sqlite3_errmsg(db));return send(http::status::ok,result);}
    auto st=prepare(db,"SELECT id,datetime,input_json,result_json FROM works WHERE username=? ORDER BY id DESC LIMIT 50");bind_text(st.get(),1,s->user,db);
    std::string out="[";int rc;while((rc=sqlite3_step(st.get()))==SQLITE_ROW){if(out.size()>1)out+=",";
        auto col=[&](int i){return std::string(reinterpret_cast<const char*>(sqlite3_column_text(st.get(),i)));};
        out+="{\"id\":"+std::to_string(sqlite3_column_int64(st.get(),0))+",\"datetime\":"+quote(col(1))+",\"input\":"+col(2)+",\"result\":"+col(3)+"}";}
    if(rc!=SQLITE_DONE)throw std::runtime_error(sqlite3_errmsg(db));return send(http::status::ok,out+"]");
}
int main(int argc,char** argv){try{
    const int port=argc>1?std::stoi(argv[1]):8080; if(port<1||port>65535)throw std::runtime_error("Invalid port");
    std::filesystem::create_directories("data");sqlite3* raw=nullptr;int rc=sqlite3_open("data/bdds.db",&raw);
    std::unique_ptr<sqlite3,decltype(&sqlite3_close)> db(raw,sqlite3_close);sqlcheck(rc,raw);
    sqlcheck(sqlite3_exec(raw,"CREATE TABLE IF NOT EXISTS works(id INTEGER PRIMARY KEY, username TEXT NOT NULL, datetime TEXT DEFAULT CURRENT_TIMESTAMP, input_json TEXT NOT NULL, result_json TEXT NOT NULL)",nullptr,nullptr,nullptr),raw);
    boost::asio::io_context ctx;tcp::acceptor server(ctx,{boost::asio::ip::make_address("127.0.0.1"),static_cast<unsigned short>(port)});
    std::cout<<"Server running on http://127.0.0.1:"<<port<<"\n"<<std::flush;
    for(;;){tcp::socket socket(ctx);server.accept(socket);boost::beast::flat_buffer buffer;
        http::request_parser<http::string_body> parser;parser.body_limit(8192);boost::system::error_code ec;http::read(socket,buffer,parser,ec);if(ec)continue;
        auto req=parser.release();Res res;try{res=handle(req,raw);}catch(const std::exception& e){std::cerr<<e.what()<<"\n";res=response(req,http::status::internal_server_error,"{\"error\":\"Internal server error\"}");}
        http::write(socket,res,ec);std::cout<<req.method_string()<<' '<<req.target()<<" -> "<<res.result_int()<<'\n'<<std::flush;socket.shutdown(tcp::socket::shutdown_both,ec);}
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}

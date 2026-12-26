// app/server_list: the list read from servers.json (the repository's own
// too), and the saved server following it.
#include "app/server_list.h"

#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>

#define CHECK(test) do { if (!(test)) { std::fprintf(stderr, "line %d: %s\n", __LINE__, #test); return 1; } } while (0)

int main() {
    using namespace app::servers;
    {
        const auto l = parse(R"( {"note": {"a": [1, "]"]}, "servers": [
            {"name": "Brazil", "address": "br.example.com", "since": 2026},
            {"address": "eu.example.com:7000", "name": "Europe"} ], "x": null} )");
        CHECK(l && l->size() == 2);
        CHECK((*l)[0].name == "Brazil" && (*l)[0].address == "br.example.com:7777");
        CHECK((*l)[1].name == "Europe" && (*l)[1].address == "eu.example.com:7000");
    }
    CHECK(parse(R"({"servers": []})") && parse(R"({"servers": []})")->empty());
    // entries that cannot be used are left out, the others kept
    {
        const auto l = parse(R"({"servers": [{}, {"name": "No address"}, {"name": "", "address": "a"}, {"name": 5, "address": "a"},
            {"name": "Bad port", "address": "a:99999"}, {"name": "A name that is far too long to show", "address": "a"},
            {"name": "line\nbreak", "address": "a"}, {"name": "Good", "address": "a"}, {"name": "Good", "address": "b"}]})");
        CHECK(l && l->size() == 1 && (*l)[0].name == "Good" && (*l)[0].address == "a:7777");
    }
    {
        std::string many = "{\"servers\": [";
        for (int i = 0; i < 50; ++i) many += (i ? "," : "") + ("{\"name\": \"s" + std::to_string(i) + "\", \"address\": \"h\"}");
        CHECK(parse(many + "]}") && parse(many + "]}")->size() == kMaxServers);
    }
    // not a list: an error page, a cut answer, something after it
    for (const char *bad : {"", "404: Not Found", "<html></html>", "[]", "{}", R"({"servers": {}})", R"({"servers": ["a"]})",
                            R"({"servers": [{"name": "a", "address": "b"})", R"({"servers": [{"name": "a", "address": "b"},]})",
                            R"({"servers": []} x)", R"({"servers": [], "servers": []})"})
        CHECK(!parse(bad));
    // the repository's own
    {
        std::ifstream f(SERVERS_JSON, std::ios::binary);
        const std::string text{std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>()};
        const auto l = parse(text);
        size_t names = 0;
        for (size_t at = 0; (at = text.find("\"name\"", at)) != std::string::npos; ++at) ++names;
        CHECK(l && !l->empty() && l->size() == names); // every entry is usable
    }
    CHECK(url("someone/game") == "https://raw.githubusercontent.com/someone/game/main/servers.json");

    // the saved server
    const std::vector<Server> list = {{"Brazil", "new.example.com:7777"}, {"Europe", "eu.example.com:7777"}};
    Saved s = follow(list, {"Brazil", "old.example.com:7777"}); // moved: its new address
    CHECK(s.name == "Brazil" && s.address == "new.example.com:7777");
    s = follow(list, {"Asia", "asia.example.com:7777"}); // gone: none
    CHECK(s.name.empty() && s.address.empty());
    s = follow(list, {"", "192.168.0.10"}); // the player's own: as typed
    CHECK(s.name.empty() && s.address == "192.168.0.10");
    s = follow(list, {"", "eu.example.com"}); // typed before the list had it
    CHECK(s.name == "Europe" && s.address == "eu.example.com:7777");
    s = follow(list, {});
    CHECK(s.name.empty() && s.address.empty());
    s = follow({}, {"", "192.168.0.10"});
    CHECK(s.address == "192.168.0.10");

    CHECK(fastest({}) == -1 && fastest({-1, -1}) == -1);
    CHECK(fastest({230, 32}) == 1 && fastest({-1, 230}) == 1 && fastest({0, 5}) == 0);
    std::puts("server list: ok");
    return 0;
}

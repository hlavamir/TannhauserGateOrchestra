// Do the messages between page and plugin survive, whatever they contain and whatever the system's language? Runs on every system.
#include "../src/json.h"
#include <clocale>
#include <limits>
using namespace fo;
static int fails = 0;
static void check(bool ok, const char* what) { std::printf("%s  %s\n", ok ? "ok  " : "FAIL", what); fails += !ok; }
int main() {
    const char* comma = nullptr; for (const char* l : {"de_DE.UTF-8", "de_DE", "German_Germany.1252", "de-DE"}) if (std::setlocale(LC_ALL, l)) { char b[8]; std::snprintf(b, sizeof b, "%.1f", .5); if (b[1] == ',') { comma = l; break; } }
    std::printf("      decimal comma: %s\n", comma ? comma : "no such language here, not tried");
    { std::vector<double> v = {0, -1.5, .1, 1. / 3, 1e-300, 1.7976931348623157e308, 20000, -2.2250738585072014e-308}, w; std::string o; add(o, v); Json j; check(Json::parse(o, j) && (w = j.numbers()) == v, "numbers come back exactly"); check(o.find("0.1") != std::string::npos, "with a point"); }
    { std::string o; add(o, std::vector<double>{NAN, INFINITY}); check(o == "[0,0]", "what is no number becomes 0"); }
    { const std::string s = "Tannh\xc3\xa4user \"A\\B\" \n\t\x01 \xf0\x9f\x8e\xb9"; std::string o; add(o, s); Json j; check(Json::parse(o, j) && j.s == s, "text comes back, umlauts and quotes included"); }
    { std::string o; add(o, std::string("a\xff" "b\xed\xa0\x80\xc3")); check(o == "\"a?b????\"", "broken text doesn't break the message"); }
    { Json j; check(Json::parse(" { \"set\" : [ 1 , 2.5e-1 ] , \"bulk\":true,\"name\":\"\\u00e4\\ud83c\\udfb9\\/\",\"n\":null, \"o\":{\"x\":[[]]} } ", j) && j["set"].numbers() == std::vector<double>{1, .25} && j["bulk"].yes() && j["name"].s == "\xc3\xa4\xf0\x9f\x8e\xb9/" && !j["n"] && !j["nothing"] && j["o"]["x"].a.size() == 1, "a message is read"); }
    { int bad = 0; Json j; for (const char* t : {"", "{", "[1,", "[1,]", "{\"a\"}", "{\"a\":1,}", "\"abc", "\"\\x\"", "\"\\ud800\"", "1 2", "nul", "--1", "1.2.3", "[1]]"}) bad += Json::parse(t, j) || j; check(!bad, "broken messages are refused"); check(!Json::parse(std::string(5000, '['), j), "and so are endless ones"); }
    std::printf("%d failed\n", fails); return fails;
}

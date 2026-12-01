// Online: each player's custom car told to the room (app/online_cars.h).
#include "app/online_cars.h"

#include <cstdio>
#include <string>

static int failures = 0;
#define CHECK(x) \
    do { \
        if (!(x)) ++failures, std::fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #x); \
    } while (0)

int main() {
    using app::online::CarChoices;
    const std::string id = "0123456789abcdef";

    // The message: the sender's CAR NUMBER, its folder percent-encoded, its identity
    CHECK(CarChoices::message(3, "fusca", id) == "car=3:fusca:" + id);
    CHECK(CarChoices::message(2, "", "") == "car=2:");
    CHECK(CarChoices::message(1, "Meu Carro", id) == "car=1:Meu%20Carro:" + id);

    int car = 0;
    CarChoices::Choice choice;
    CHECK(CarChoices::parse("car=1:Meu%20Carro:" + id, car, choice) && car == 1 && choice.told &&
          choice.folder == "Meu Carro" && choice.id == id);
    CHECK(CarChoices::parse("car=8:", car, choice) && car == 8 && choice.told && choice.folder.empty() && choice.id.empty());
    // refused: no such car number, an id not 16 hex digits, a folder that is a path
    CHECK(!CarChoices::parse("car=0:fusca:" + id, car, choice));
    CHECK(!CarChoices::parse("car=9:fusca:" + id, car, choice));
    CHECK(!CarChoices::parse("car=3:fusca:0123", car, choice));
    CHECK(!CarChoices::parse("car=3:fusca:0123456789ABCDEF", car, choice));
    CHECK(!CarChoices::parse("car=3:fusca", car, choice));
    CHECK(!CarChoices::parse("car=3:..:" + id, car, choice));
    CHECK(!CarChoices::parse("car=3:%2E%2E%2Fetc:" + id, car, choice));
    CHECK(!CarChoices::parse("car=3:a%5Cb:" + id, car, choice));
    CHECK(!CarChoices::parse("car=3:" + std::string(65, 'a') + ":" + id, car, choice));
    CHECK(!CarChoices::parse("car=3x", car, choice));

    // Receiving: a car message is ours (true), even a malformed one (ignored); others are not
    CarChoices room;
    CHECK(!room.of(4).told);
    CHECK(room.receive("car=4:escort:" + id) && room.of(4).told && room.of(4).folder == "escort");
    CHECK(room.receive("car=4:") && room.of(4).told && room.of(4).folder.empty()); // changed to the game's car
    CHECK(room.receive("car=5:../x:" + id) && !room.of(5).told);
    CHECK(!room.receive("pos=3:1") && !room.receive("course=2"));
    CHECK(!room.of(0).told && !room.of(9).told);
    room.clear(); // a new ring
    CHECK(!room.of(4).told);

    // Telling: nothing before set_own, then at once, then every 10 s, and at once again on a change or a new ring
    CarChoices own;
    CHECK(own.own(2).empty());
    own.set_own("", "");
    CHECK(own.own(2) == "car=2:");
    own.set_own("fusca", id);
    CHECK(own.own(2) == "car=2:fusca:" + id);
    unsigned quiet = 0;
    while (own.own(2).empty() && quiet < 10000) ++quiet;
    CHECK(quiet == CarChoices::kRepeatFrames - 1); // the 575th frame tells again
    own.set_own("fusca", id); // the same car: no extra message
    CHECK(own.own(2).empty());
    own.clear();
    CHECK(own.own(2) == "car=2:fusca:" + id);
    CHECK(own.own(0).empty() && own.own(9).empty()); // not in a ring
    own.set_own("", "x");
    CHECK(own.own(2) == "car=2:" && own.own_choice().id.empty());

    if (!failures) std::printf("online cars: all checks passed\n");
    return failures ? 1 : 0;
}

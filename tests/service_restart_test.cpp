// SPDX-License-Identifier: GPL-3.0-only
#include "control/service_restart.hpp"
#include <cassert>
#include <iostream>
using prospero::RestartWatch;

int main() {
    constexpr bool refused = true, open = false, works = true, resting = false;
    const auto readable = [] { return true; };
    const auto unreadable = [] { return false; };
    {
        // On a working console two refusals in a row start the services again, one alone doesn't.
        RestartWatch watch;
        assert(!watch.feed(open, works, readable));
        assert(!watch.feed(refused, works, readable));
        assert(!watch.feed(open, works, readable));
        assert(!watch.feed(refused, works, readable));
        assert(watch.feed(refused, works, readable));
        assert(!watch.waiting());
    }
    {
        // Ports that never opened are a failed start, which isn't answered with another one.
        RestartWatch watch;
        for (int i = 0; i < 5; ++i) assert(!watch.feed(refused, works, readable));
        for (int i = 0; i < 500; ++i) assert(!watch.feed(refused, resting, readable));
        assert(!watch.feed(refused, works, readable));
    }
    {
        // Rest mode takes the ports on the way there: nothing starts until the console works again, then at the first look.
        RestartWatch watch;
        assert(!watch.feed(open, works, readable));
        assert(!watch.feed(open, resting, readable));
        assert(!watch.waiting());
        for (int i = 0; i < 10; ++i) {
            assert(!watch.feed(refused, resting, readable));
            assert(watch.waiting());
        }
        assert(watch.feed(refused, works, readable));
    }
    {
        // The files the services need are asked for only once nothing else holds them, and waited for.
        RestartWatch watch;
        int asked = 0;
        bool there = false;
        const auto files = [&] { return ++asked, there; };
        assert(!watch.feed(open, works, files));
        for (int i = 0; i < 10; ++i) assert(!watch.feed(refused, resting, files));
        assert(asked == 0);
        for (int i = 0; i < 20; ++i) assert(!watch.feed(refused, works, files));
        assert(asked == 20 && watch.waiting());
        there = true;
        assert(watch.feed(refused, works, files));
    }
    {
        // Files that stay away (a drive that was unplugged) don't keep the host without its ports for good.
        RestartWatch watch;
        assert(!watch.feed(open, works, unreadable));
        assert(!watch.feed(refused, resting, unreadable));
        int looks = 1;
        while (!watch.feed(refused, works, unreadable)) ++looks;
        assert(looks == 60);
        // Once the ports were there again, the next loss gets the whole time.
        assert(!watch.feed(open, works, unreadable));
        assert(!watch.feed(refused, resting, unreadable));
        assert(!watch.feed(refused, works, unreadable));
    }
    {
        // The same without a look on the way to rest mode, as on a console whose power state can't be read.
        RestartWatch watch;
        assert(!watch.feed(open, works, unreadable));
        assert(!watch.feed(refused, works, unreadable));
        assert(!watch.waiting());
        assert(!watch.feed(refused, works, unreadable));
        assert(watch.waiting());
        assert(watch.feed(refused, works, readable));
        assert(!watch.feed(open, works, readable));
        assert(!watch.waiting());
    }
    {
        // A refusal right before the console leaves its working state doesn't count towards a start on the way there.
        RestartWatch watch;
        assert(!watch.feed(open, works, readable));
        assert(!watch.feed(refused, works, readable));
        assert(!watch.feed(refused, resting, readable));
        assert(!watch.feed(refused, resting, readable));
        assert(watch.feed(refused, works, readable));
    }
    {
        // The ports stay usable through rest mode (seen on 11.40): nothing starts again, and the next loss counts from zero.
        RestartWatch watch;
        assert(!watch.feed(open, works, readable));
        assert(!watch.feed(refused, resting, readable));
        assert(!watch.feed(open, works, readable));
        assert(!watch.waiting());
        assert(!watch.feed(refused, works, readable));
        assert(watch.feed(refused, works, readable));
    }
    {
        // A power state that never says "works" again doesn't keep the host without its ports for good.
        RestartWatch watch;
        assert(!watch.feed(open, works, readable));
        int looks = 1;
        while (!watch.feed(refused, resting, readable)) ++looks;
        assert(looks == 120);
    }

    std::cout << "PASS: service restart (two refusals on a working console, none on the way to rest mode, the first look "
                 "after it, a power state or files that stay away)\n";
}

#include "safira/jobs.hpp"

#include <bit>
#include <limits>

namespace safira {
namespace {

using std::to_string;

constexpr float stopRadius = 7.5f;
constexpr float gateRadius = 9.0f;
constexpr float stopSpeed = 3.0f;
constexpr float breakage = 0.18f;
constexpr float gentle = 0.04f;
constexpr int bonus = 50;
constexpr int siteCount = static_cast<int>(Site::Count);
static_assert(siteCount < 32 && static_cast<int>(Site::Depot) == 0);
constexpr std::uint32_t trailMask = (1u << siteCount) - 2u; // exclude the depot

enum class Service { Passenger, Fragile, Express, Supply, Rally, Books };

struct Contract {
    Service service{};
    std::string_view name;
    std::array<Site, 4> stops{};
    int legs{1};
    int circuit{-1};
};

struct Circuit {
    std::string_view name;
    int seconds;
    std::array<Vec, 9> points; // start and eight drive-through gates
};

constexpr Vec junction(int col, int row) { return {grid(col), grid(row)}; }

// Fixed courses let a driver compare times across visits to the board.
constexpr std::array<Circuit, 3> circuits{{
    {"Breakwater", 115, {
        junction(6,10), junction(3,10), junction(3,11), junction(8,11),
        junction(8,8), junction(10,8), junction(10,9), junction(6,9), junction(6,10)
    }},
    {"Apricot Hill", 96, {
        junction(2,3), junction(2,1), junction(6,1), junction(6,4),
        junction(4,4), junction(4,2), junction(3,2), junction(3,3), junction(2,3)
    }},
    {"Copper Loop", 103, {
        junction(8,5), junction(10,5), junction(10,2), junction(11,2),
        junction(11,7), junction(9,7), junction(9,4), junction(8,4), junction(8,5)
    }}
}};

struct Pickup {
    Site site;
    std::string_view name;
};

constexpr std::array<Pickup, 9> riders{{
    {Site::Depot, "Dispatcher"}, {Site::Pier, "Deckhand"}, {Site::Bakery, "Baker"},
    {Site::Clinic, "Nurse"}, {Site::Museum, "Guide"}, {Site::Souk, "Tailor"},
    {Site::School, "Teacher"}, {Site::Printshop, "Binder"}, {Site::Workshop, "Welder"}
}};

constexpr std::array riderDestinations{
    Site::Station, Site::TeaHouse, Site::Orchard, Site::Library, Site::Council,
    Site::Terminal, Site::Garden, Site::Stadium, Site::Archive, Site::Lighthouse
};

struct Shipment {
    Site site;
    std::string_view name;
    std::array<Site, 4> clients;
};

constexpr std::array<Shipment, 5> delicate{{
    {Site::Workshop, "Glass lamps", {Site::TeaHouse, Site::Mosque, Site::Museum, Site::Library}},
    {Site::Souk, "Tea glasses", {Site::Terminal, Site::TeaHouse, Site::Pier, Site::Garden}},
    {Site::Warehouse, "Lenses", {Site::Observatory, Site::Clinic, Site::School, Site::Lighthouse}},
    {Site::Bakery, "Honey cakes", {Site::Council, Site::Garden, Site::Stadium, Site::TeaHouse}},
    {Site::Pier, "Ceramics", {Site::Museum, Site::Souk, Site::Station, Site::TeaHouse}}
}};

constexpr std::array<Shipment, 5> urgent{{
    {Site::Printshop, "Playbills", {Site::Garden, Site::Stadium, Site::Museum, Site::School}},
    {Site::Workshop, "Pump belt", {Site::Orchard, Site::Pier, Site::Clinic, Site::Terminal}},
    {Site::Orchard, "Fresh figs", {Site::Bakery, Site::TeaHouse, Site::Souk, Site::Pier}},
    {Site::Archive, "Plans", {Site::Council, Site::Workshop, Site::School, Site::Library}},
    {Site::Station, "Post bags", {Site::Depot, Site::Terminal, Site::Pier, Site::Lighthouse}}
}};

constexpr std::array<Pickup, 4> supplies{{
    {Site::Bakery, "Flatbread"}, {Site::Orchard, "Fruit boxes"},
    {Site::Souk, "Lunch tins"}, {Site::Warehouse, "Water flasks"}
}};

// Draw without replacement. A save needs only its board number even in
// mid-round, and changing other systems' random seeds never changes a job.
Contract roundTrip(std::uint32_t seed, bool books) {
    const Pickup cargo = books ? Pickup{Site::Library, "Reading round"}
                               : supplies[seed % supplies.size()];
    Contract c{books ? Service::Books : Service::Supply, cargo.name, {cargo.site}, 3};
    std::array stops{Site::School, Site::Clinic, Site::Garden, Site::Pier,
                     Site::Station, Site::Stadium, Site::Workshop, Site::Terminal};
    for (int i = 1; i <= c.legs; ++i) {
        seed = 1664525u * seed + 1013904223u;
        const auto left = stops.size() - static_cast<std::size_t>(i - 1);
        const auto pick = (seed >> 8) % left;
        c.stops[i] = stops[pick];
        stops[pick] = stops[left - 1];
    }
    return c;
}

Contract offer(std::uint32_t board, int slot) {
    if (slot == 0) {
        const auto& p = riders[board % riders.size()];
        const auto dest = riderDestinations[(3u * board) % riderDestinations.size()];
        return {Service::Passenger, p.name, {p.site, dest}};
    }
    if (slot == 1) {
        const auto batch = board / 3u;
        if (board % 3u == 2) return roundTrip(batch, false);
        const bool fragile = board % 3u == 0;
        const auto& items = fragile ? delicate : urgent;
        const auto& p = items[batch % items.size()];
        return {fragile ? Service::Fragile : Service::Express,
                p.name, {p.site, p.clients[batch % p.clients.size()]}};
    }
    if (slot == 2) {
        const int id = static_cast<int>((board + board / 3u) % circuits.size());
        return {Service::Rally, circuits[id].name, {}, 8, id};
    }
    return roundTrip(board + 701u, true);
}

Vec stop(const City& city, const Contract& c, int step) {
    if (c.service == Service::Rally) return circuits[c.circuit].points[step];
    return city.at(c.stops[step]).pos;
}

// The city is orthogonal. Length along both axes gives a fare and a clock
// that scale with the distance actually driven instead of straight-line range.
int meters(const City& city, const Contract& c) {
    float total = 0;
    for (int i = 1; i <= c.legs; ++i) {
        const Vec leg = stop(city, c, i) - stop(city, c, i - 1);
        total += std::abs(leg.x) + std::abs(leg.y);
    }
    return static_cast<int>(std::round(total));
}

int allowance(const City& city, const Contract& c) {
    if (c.service == Service::Rally) return circuits[c.circuit].seconds;
    if (c.service == Service::Express) return 18 + meters(city, c) / 10;
    return 0;
}

int fare(const City& city, const Contract& c) {
    const int lengthPay = 5 * (meters(city, c) / 50);
    switch (c.service) {
    case Service::Passenger: return 95 + lengthPay;
    case Service::Fragile:   return 145 + lengthPay;
    case Service::Express:   return 155 + lengthPay;
    case Service::Supply:    return 190 + lengthPay;
    case Service::Rally:     return 170 + lengthPay;
    case Service::Books:     return 180 + lengthPay;
    }
    return 0;
}

std::string serviceName(Service s) {
    switch (s) {
    case Service::Passenger: return "Passenger";
    case Service::Fragile:   return "Fragile";
    case Service::Express:   return "Express";
    case Service::Supply:    return "Supply";
    case Service::Rally:     return "Rally";
    case Service::Books:     return "Bookmobile";
    }
    return {};
}

std::string secondsText(float seconds) {
    const int tenths = static_cast<int>(std::round(seconds * 10.0f));
    return to_string(tenths / 10) + "." + to_string(tenths % 10) + "s";
}

std::string rule(const City& city, const Jobs& j, const Contract& c) {
    switch (c.service) {
    case Service::Rally: {
        const float best = j.records[c.circuit];
        return "8 gates in " + to_string(allowance(city, c)) + "s. "
            + (best > 0 ? "Best " + secondsText(best) + ". " : "Drive through each gate. ")
            + "D50 with 20% time left.";
    }
    case Service::Express: return to_string(allowance(city, c)) + "s. D50 with 20% time left.";
    case Service::Fragile: return "18% new damage breaks cargo.";
    case Service::Supply: return "Three drops. D50 for a smooth ride.";
    case Service::Books: return "Three reading stops. Earn extra reputation.";
    case Service::Passenger: return "D50 under 4% new damage.";
    }
    return {};
}

JobRow listing(const Jobs& j, const City& city, int slot) {
    const auto c = offer(j.board, slot);
    std::string routeText;
    if (c.service != Service::Rally) {
        routeText = city.at(c.stops[0]).name;
        if (c.legs == 1) routeText += " > " + city.at(c.stops[1]).name;
        routeText += ". ";
    }
    return {serviceName(c.service) + " / " + std::string(c.name) + "  +D" + to_string(fare(city, c)),
            routeText + rule(city, j, c), true};
}

void credit(int& value, int amount) {
    value = std::min(value, std::numeric_limits<int>::max() - amount) + amount;
}

bool hasCar(const std::vector<Car>& cars, int index) {
    return index >= 0 && static_cast<std::size_t>(index) < cars.size();
}

void refresh(Jobs& j) {
    ++j.board;
    j.slot = -1;
    j.step = 0;
    j.car = -1;
    j.startDamage = 0;
    j.remaining = 0;
}

// A collection of small observations in Site order, unlocked by proximity.
constexpr std::array<std::string_view, siteCount> glimpses{{
    "", "Shoes line the shaded arcade.", "A date palm shelters the benches.",
    "Blue shutters keep the maps cool.", "The first tray sells out at dawn.",
    "Each boat has a painted lantern.", "Coppersmiths sign their pots below.",
    "Pupils tend a kitchen garden.", "Jasmine winds around the pergola.",
    "A little scale weighs loose saffron.", "The clock is wound by hand.",
    "A brass dial marks the solstices.", "Residents post notices by the gate.",
    "The old press still prints in two inks.", "Swifts nest under the gallery.",
    "Sailcloth shades the loading dock.", "A brass cup hangs from a chain.",
    "Readers trade bookmarks at the door.", "The tide leaves a ring on each pier.",
    "A sprig of mint comes with each pot.", "Grass mats catch the ripest figs.",
    "A pearl diver donated his compass.", "Families play football after sunset.",
    "Gulls follow the early ferry."
}};

int nearestNewSite(const Jobs& j, const City& city, Vec pos) {
    int best = -1;
    float nearest = std::numeric_limits<float>::max();
    for (int i = 1; i < siteCount; ++i) {
        if ((j.discoveries & (1u << i)) != 0) continue;
        const float d = lengthSq(city.places[i].pos - pos);
        if (d < nearest) {
            nearest = d;
            best = i;
        }
    }
    return best;
}

std::string discover(Jobs& j, const City& city, Player& p) {
    if (j.discoveries == trailMask) return {};
    const int i = nearestNewSite(j, city, p.pos);
    if (i < 0 || distance(p.pos, city.places[i].pos) > stopRadius) return {};
    j.discoveries |= 1u << i;
    if (j.guide == i) j.guide = nearestNewSite(j, city, p.pos);
    if (j.discoveries == trailMask) {
        credit(p.money, 250);
        credit(p.reputation, 5);
        return "City trail complete! All 23 landmarks. +D250 and +5 reputation.";
    }
    credit(p.money, 10);
    return city.places[i].name + " / " + std::string(glimpses[i]) + " +D10";
}

struct Upgrade {
    std::string_view title, detail;
    int Player::*level;
    std::array<int, 3> prices;
};

constexpr std::array<Upgrade, 3> upgrades{{
    {"Engine", "Raise acceleration and top speed for every fleet car.", &Player::engine, {300, 580, 950}},
    {"Grip", "Give every fleet car more traction in a turn.", &Player::grip, {240, 450, 780}},
    {"Armor", "Reinforce all fleet cars against collision damage.", &Player::armor, {260, 490, 840}}
}};

constexpr std::array<int, 3> contributions{160, 320, 480};
constexpr std::array<std::string_view, 3> milestones{
    "Buy folding bookshelves for a library van.",
    "Help the library fit out a secondhand van.",
    "Stock the van with books and open a new delivery route."
};

int repairCost(const Car& car) {
    return 10 + static_cast<int>(std::ceil(110.0f * car.damage));
}

JobRow paidRow(std::string title, std::string_view detail, int cost, int funds) {
    const bool enough = funds >= cost;
    return {title + "  D" + to_string(cost), enough ? std::string(detail)
        : "Need D" + to_string(cost - funds) + " more. " + std::string(detail), enough};
}

JobRow repairRow(const Jobs& j, const Player& p, const std::vector<Car>& cars) {
    if (!hasCar(cars, p.car)) return {"Mobile repair", "Enter a car to call a mechanic.", false};
    const auto& car = cars[p.car];
    if (car.damage <= 0) return {"Mobile repair", "This car needs no repairs.", false};
    if (j.car == p.car) return {"Mobile repair", "Return after this job to repair the pickup car.", false};
    if (length(car.vel) > stopSpeed) return {"Mobile repair", "Pull over before calling a mechanic.", false};
    return paidRow("Mobile repair", "Repair all damage to this car.", repairCost(car), p.money);
}

JobRow projectRow(const Jobs& j, const City& city, const Player& p) {
    if (j.library < 3) {
        const auto i = j.library;
        return paidRow("Bookmobile " + to_string(i) + "/3", milestones[i], contributions[i], p.money);
    }
    if (j.active()) return {"Bookmobile 3/3", "Finish your job to drive a library round.", false};
    JobRow books = listing(j, city, 3);
    books.detail = "3/3 funded. " + books.detail;
    return books;
}

JobRow trailRow(const Jobs& j) {
    const std::string summary = to_string(j.completed) + " jobs / " + to_string(j.perfect) + " bonuses. ";
    const std::string title = "City trail " + to_string(std::popcount(j.discoveries))
                            + "/" + to_string(siteCount - 1);
    if (j.discoveries == trailMask) return {title, summary + "All landmarks found.", false};
    if (j.active()) return {title, summary + "Finish your job to pin the trail.", false};
    if (j.guide >= 0) return {title + " / Unpin", summary + "Return to your story route.", true};
    return {title + " / Pin", summary + "Track the nearest new landmark.", true};
}

} // namespace

std::vector<JobRow> jobMenu(const Jobs& j, const City& city, const Player& p,
                            const std::vector<Car>& cars) {
    std::vector<JobRow> rows;
    rows.reserve(9);
    if (!j.active()) {
        for (int i = 0; i < 3; ++i) rows.push_back(listing(j, city, i));
    } else {
        const auto c = offer(j.board, j.slot);
        const Target t = jobTarget(j, city);
        auto info = listing(j, city, j.slot);
        info.enabled = false;
        rows.push_back(info);
        rows.push_back({"Next / " + t.title, t.detail, false});
        rows.push_back({"Release contract", "End this job without pay and refresh all three offers.", true});
        if (j.step > 0 && c.service == Service::Fragile && hasCar(cars, j.car)) {
            const float damage = std::max(0.0f, cars[j.car].damage - j.startDamage);
            rows[0].detail = "New damage " + to_string(static_cast<int>(damage * 100.0f))
                           + "%. " + rule(city, j, c);
        }
    }
    for (const auto& u : upgrades) {
        const int level = p.*u.level;
        const std::string title = std::string(u.title) + " " + to_string(level) + "/3";
        if (level >= 3) rows.push_back({title, "Fleet upgrade complete.", false});
        else rows.push_back(paidRow(title, u.detail, u.prices[level], p.money));
    }
    rows.push_back(repairRow(j, p, cars));
    rows.push_back(projectRow(j, city, p));
    rows.push_back(trailRow(j));
    return rows;
}

std::string selectJob(Jobs& j, const City& city, Player& p, std::vector<Car>& cars, int row) {
    // Use the same checks as the menu even for keyboard shortcuts.
    const auto rows = jobMenu(j, city, p, cars);
    if (row < 0 || static_cast<std::size_t>(row) >= rows.size()) return {};
    if (!rows[row].enabled) return rows[row].detail;
    if (row < 3 && j.active()) {
        refresh(j);
        return "Contract released. New offers are available.";
    }
    if (row < 3 || (row == 7 && j.library == 3)) {
        j.slot = row == 7 ? 3 : row;
        j.guide = -1;
        return "Booked. Slow down in a car and press E at the marker.";
    }
    if (row < 6) {
        const auto& u = upgrades[row - 3];
        int& level = p.*u.level;
        p.money -= u.prices[level];
        ++level;
        return std::string(u.title) + " upgraded to level " + to_string(level) + " across the fleet.";
    }
    if (row == 6) {
        auto& car = cars[p.car];
        p.money -= repairCost(car);
        car.damage = 0;
        return "The mechanic has repaired your car.";
    }
    if (row == 7) {
        p.money -= contributions[j.library];
        ++j.library;
        credit(p.reputation, j.library);
        if (j.library == 1) return "New shelves for the library. +1 reputation.";
        if (j.library == 2) return "The library van is roadworthy. +2 reputation.";
        return "Bookmobile funded! Reading rounds unlocked. +3 reputation.";
    }
    j.guide = j.guide < 0 ? nearestNewSite(j, city, p.pos) : -1;
    return j.guide < 0 ? "City trail unpinned." : "Trail pinned. Approach each landmark to discover it.";
}

Target jobTarget(const Jobs& j, const City& city) {
    if (!j.active()) {
        if (j.guide < 0) return {};
        const auto& place = city.places[j.guide];
        return {place.pos, place.name, "City trail / Come close to discover", true};
    }
    const auto c = offer(j.board, j.slot);
    const Vec pos = stop(city, c, j.step);
    const bool rally = c.service == Service::Rally;
    if (j.step == 0) {
        const std::string title = rally ? std::string(c.name) : city.at(c.stops[0]).name;
        return {pos, title, serviceName(c.service) + " / Stop in a car and press E", true};
    }
    const auto progress = to_string(j.step) + "/" + to_string(c.legs);
    if (rally) {
        return {pos, std::string(c.name) + " " + progress,
                secondsText(j.remaining) + " / Drive through the gate", true};
    }
    std::string status = serviceName(c.service);
    if (c.legs > 1) status += " " + progress;
    if (c.service == Service::Express) status += " " + secondsText(j.remaining);
    if (c.service == Service::Fragile) status += " / Avoid impacts";
    return {pos, city.at(c.stops[j.step]).name, status + " / Stop and press E", true};
}

namespace {

std::string finish(Jobs& j, const City& city, Player& p, const Car& car, const Contract& c) {
    const int limit = allowance(city, c);
    const bool quick = limit > 0 && j.remaining >= 0.2f * static_cast<float>(limit);
    const bool smooth = car.damage < 1 && car.damage < j.startDamage + gentle;
    const bool earnedBonus = limit > 0 ? quick : smooth;
    const int payout = fare(city, c) + (earnedBonus ? bonus : 0);
    std::string result = serviceName(c.service);
    if (c.service == Service::Rally) {
        const float elapsed = static_cast<float>(limit) - j.remaining;
        auto& best = j.records[c.circuit];
        result += " " + secondsText(elapsed);
        if (best == 0 || elapsed < best) {
            best = elapsed;
            result += " personal best!";
        }
    } else {
        result += " complete.";
    }
    credit(j.completed, 1);
    if (earnedBonus) credit(j.perfect, 1);
    credit(p.money, payout);
    credit(p.reputation, c.service == Service::Books ? 4 : 1);
    refresh(j);
    result += " +D" + to_string(payout);
    if (earnedBonus) result += quick ? " with time bonus." : " with care bonus.";
    return result;
}

std::string advance(Jobs& j, const City& city, Player& p, const std::vector<Car>& cars,
                    float dt, bool interact) {
    const auto c = offer(j.board, j.slot);
    const bool gate = j.step > 0 && c.service == Service::Rally;
    if (j.step > 0) {
        // Elapsed time counts even on foot and before checking the marker.
        if (j.remaining > 0) {
            j.remaining -= dt;
            if (j.remaining <= 0) {
                refresh(j);
                return "Time ran out. Open the board for a new job.";
            }
        }
        if (!hasCar(cars, j.car)) {
            refresh(j);
            return "Pickup car unavailable. The job was released.";
        }
        if (c.service == Service::Fragile && cars[j.car].damage >= j.startDamage + breakage) {
            refresh(j);
            return "Cargo damaged. Add armor in J to protect future loads.";
        }
    }
    if (!interact && !gate) return {};
    if (distance(p.pos, stop(city, c, j.step)) > (gate ? gateRadius : stopRadius)) {
        return interact ? "Follow the active job marker, or release the job in J." : "";
    }
    if (j.step > 0 && p.car != j.car) {
        return interact ? "Return in the car you used at pickup." : "";
    }
    if (!hasCar(cars, p.car)) return "Bring a car to the pickup point.";
    const Car& car = cars[p.car];
    if (!gate && length(car.vel) > stopSpeed) return "Come to a stop and press E.";
    if (j.step == 0) {
        // Leave enough headroom to measure fragile cargo damage up to failure.
        if (c.service == Service::Fragile && car.damage > 1.0f - breakage)
            return "Repair this car in J or choose a less damaged car.";
        j.car = p.car;
        j.startDamage = car.damage;
        j.remaining = static_cast<float>(allowance(city, c));
        j.step = 1;
        return rule(city, j, c);
    }
    if (j.step == c.legs) return finish(j, city, p, car, c);
    ++j.step;
    if (gate) return "Gate cleared. Aim for " + to_string(j.step) + "/" + to_string(c.legs) + ".";
    return "Delivered. Next stop is " + city.at(c.stops[j.step]).name + ".";
}

} // namespace

std::string updateJobs(Jobs& j, const City& city, Player& p, const std::vector<Car>& cars,
                       float dt, bool interact) {
    if (j.active()) {
        auto message = advance(j, city, p, cars, dt, interact);
        if (!message.empty()) return message;
    }
    return discover(j, city, p);
}

bool validJobs(const Jobs& j, const std::vector<Car>& cars) {
    if (j.slot < -1 || j.slot > 3 || j.step < 0 || j.completed < 0 ||
        j.perfect < 0 || j.perfect > j.completed || j.library < 0 || j.library > 3 ||
        (j.slot == 3 && j.library != 3)) return false;
    if ((j.discoveries & ~trailMask) != 0 || j.guide < -1 || j.guide >= siteCount) return false;
    if (j.guide >= 0 && (j.guide == 0 || j.active() || (j.discoveries & (1u << j.guide)) != 0))
        return false;
    for (std::size_t i = 0; i < j.records.size(); ++i) {
        const float best = j.records[i];
        if (!std::isfinite(best) || best < 0 || best > static_cast<float>(circuits[i].seconds))
            return false;
    }
    if (j.step == 0) return j.car == -1 && j.remaining == 0 && j.startDamage == 0;
    if (!j.active() || !hasCar(cars, j.car) || !std::isfinite(j.startDamage) ||
        j.startDamage < 0 || j.startDamage > 1 || j.startDamage > cars[j.car].damage ||
        !std::isfinite(j.remaining)) return false;
    const auto c = offer(j.board, j.slot);
    if (j.step > c.legs) return false;
    if (c.service == Service::Rally) {
        return j.remaining > 0 && j.remaining <= static_cast<float>(circuits[c.circuit].seconds);
    }
    if (c.service == Service::Express) return j.remaining > 0 && j.remaining <= 18 + 2 * extent / 10;
    if (c.service == Service::Fragile && j.startDamage > 1.0f - breakage) return false;
    return j.remaining == 0;
}

} // namespace safira

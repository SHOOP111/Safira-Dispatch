#include "safira/world.hpp"

namespace safira {
namespace {

// Each district covers four blocks on a side. The outer verges inherit
// their nearest neighborhood. Boundaries follow the big cross-city streets.
constexpr District districts[3][3] = {
    {District::Heights, District::University, District::Foundry},
    {District::Medina,  District::Civic,      District::Market},
    {District::Gardens, District::Harbor,     District::Corniche}
};

constexpr float setback = 10.5f;
constexpr float frontage = pitch - 2 * setback;
constexpr float doorInset = 8.25f;

// p park, # named site, q four corners, c court, t T-alley, h parallel
// wings, v staggered villas, f loading yard, s freestanding civic building.
// Hand-placed blocks hold the skyline open along the harbor and square.
constexpr std::array<std::string_view, blocks> plan = {
    "#vsv" "ctqh" "hfth",
    "vpvt" "tp#c" "fqh#",
    "cq#v" "#stc" "h#fh",
    "vcvh" "vchq" "chpf",

    "tq#q" "#sh#" "qtqh",
    "qcpt" "c##s" "#tqc",
    "#qtq" "t#ph" "q#ht",
    "tchq" "shcs" "ctpq",

    "vpv#" "hfhc" "svpv",
    "#cvs" "#ctf" "c#qc",
    "vp#v" "th#h" "vshv",
    "svvc" "f#h#" "cpv#"
};

using Kind = BuildingKind;
enum Face { North, East, South, West };

struct Address {
    Site id;
    const char* name;
    int column, row;
    Face facing;
    float width, depth, height;
    Kind kind;
};

constexpr std::array<Address, static_cast<int>(Site::Count)> addresses = {{
    {Site::Depot,       "Safira Dispatch",     5,  6, North, 24, 17,  6.5f, Kind::Hall},
    {Site::Mosque,      "Al-Nur Mosque",       5,  5, South, 31, 29, 11.5f, Kind::Mosque},
    {Site::Clinic,      "Palm Clinic",         3,  8, East,  24, 21,  9.5f, Kind::Office},
    {Site::Archive,     "City Archive",        4,  4, East,  28, 25, 12.5f, Kind::Hall},
    {Site::Bakery,      "Sesame Bakery",       2,  4, South, 18, 14,  5.0f, Kind::Shop},
    {Site::Pier,        "Lantern Pier",        5, 11, South, 24, 14,  6.0f, Kind::Hall},
    {Site::Workshop,    "Copper Workshop",     9,  2, West,  29, 20,  7.5f, Kind::Factory},
    {Site::School,      "Olive School",        4,  2, South, 31, 23, 10.5f, Kind::Hall},
    {Site::Garden,      "Jasmine Garden",      2, 10, North, 16, 11,  4.5f, Kind::Villa},
    {Site::Souk,        "Silk Souk",           9,  6, West,  30, 28,  7.5f, Kind::Hall},
    {Site::Station,     "East Station",       11,  1, South, 31, 17, 10.0f, Kind::Hall},
    {Site::Observatory, "Hill Observatory",    0,  0, South, 20, 20, 13.0f, Kind::Landmark},
    {Site::Council,     "City Council",        7,  4, West,  31, 27, 15.0f, Kind::Hall},
    {Site::Printshop,   "Ink & Paper",         8,  5, South, 22, 15,  7.0f, Kind::Shop},
    {Site::Lighthouse,  "Cape Lighthouse",    11, 11, South, 12, 12, 24.0f, Kind::Tower},
    {Site::Warehouse,   "Sailcloth Warehouse", 4,  9, East,  33, 31, 10.5f, Kind::Warehouse},
    {Site::Fountain,    "Sabil Fountain",      6,  5, South,  7,  6,  2.0f, Kind::Landmark},
    {Site::Library,     "Public Library",      6,  1, South, 26, 24, 11.5f, Kind::Hall},
    {Site::Bridge,      "Customs Bridge",      7, 11, South, 18, 12,  5.0f, Kind::Hall},
    {Site::TeaHouse,    "Mint Tea House",      0,  6, East,  21, 16,  5.5f, Kind::Shop},
    {Site::Orchard,     "Fig Orchard",         0,  9, East,  14, 12,  5.5f, Kind::Villa},
    {Site::Museum,      "Maritime Museum",     9,  9, North, 28, 23, 12.0f, Kind::Hall},
    {Site::Stadium,     "Atlas Stadium",       2,  2, North, 35, 35,  9.0f, Kind::Landmark},
    {Site::Terminal,    "Ferry Terminal",      6, 10, East,  32, 24,  9.0f, Kind::Hall}
}};

constexpr bool validPlan() {
    std::size_t sites = 0;
    for (auto row : plan) {
        if (row.size() != blocks) return false;
        for (char mark : row) if (mark == '#') ++sites;
    }
    if (sites != addresses.size()) return false;
    for (std::size_t i = 0; i < addresses.size(); ++i) {
        const auto& a = addresses[i];
        if (static_cast<std::size_t>(a.id) != i || plan[a.row][a.column] != '#'
            || a.width > frontage || a.depth > frontage) return false;
        for (std::size_t j = 0; j < i; ++j) {
            if (addresses[j].row == a.row && addresses[j].column == a.column) return false;
        }
    }
    return true;
}
static_assert(validPlan());

// Every parcel has an independent seed, so changes to one neighborhood
// leave the facade choices, alleys and building heights elsewhere intact.
std::uint32_t mix(std::uint32_t x) {
    x ^= x >> 16;
    x *= 0x7feb352du;
    x ^= x >> 15;
    x *= 0x846ca68bu;
    return x ^ (x >> 16);
}

Kind useFor(District d, int roll) {
    using enum BuildingKind;
    constexpr Kind palette[][6] = {
        {Warehouse, Shop, Warehouse, Factory, Hall, House}, // Harbor
        {House, Shop, House, Shop, House, Villa},          // Medina
        {Villa, House, Villa, Shop, House, Villa},         // Gardens
        {Factory, Warehouse, Office, Factory, Warehouse, Shop},
        {Hall, House, Shop, Office, Hall, House},          // University
        {Villa, House, Villa, Shop, Office, Villa},        // Heights
        {Shop, House, Shop, Warehouse, Shop, Office},      // Market
        {Office, Shop, Tower, Office, Hall, House},        // Civic
        {Villa, Office, House, Shop, Tower, Villa}         // Corniche
    };
    return palette[static_cast<int>(d)][roll % 6];
}

float heightFor(Kind kind, int seed) {
    const int floors = (seed / 8) % 4;
    switch (kind) {
    case Kind::House:     return 6.1f + (floors % 3) * 2.8f;
    case Kind::Shop:      return 4.4f + (floors % 2) * 3.0f;
    case Kind::Office:    return 10.2f + floors * 3.4f;
    case Kind::Factory:   return 7.2f + floors;
    case Kind::Tower:     return 24.0f + floors * 3.6f;
    case Kind::Warehouse: return 6.5f + floors;
    case Kind::Villa:     return 5.6f + (floors % 2) * 2.8f;
    default:              return 7.0f + floors * 1.5f;
    }
}

struct Block {
    City& city;
    Vec origin;
    District district;
    std::uint32_t key;
    int turns;
    int lot{};

    // Plan each parcel with its front on the north, then rotate both the
    // geometry and the public entrance around the block center.
    Rect world(Rect r) const {
        for (int i = 0; i < turns; ++i) r = {frontage - r.y - r.h, r.x, r.h, r.w};
        r.x += origin.x;
        r.y += origin.y;
        return r;
    }

    void add(Rect local, const Address* site = nullptr, bool shop = false) {
        const int seed = static_cast<int>(mix(key + ++lot) & 0x7fffu);
        const Kind kind = site ? site->kind : shop ? Kind::Shop : useFor(district, seed);
        city.buildings.push_back({world(local), site ? site->height : heightFor(kind, seed),
                                  kind, district, seed, site ? site->id : Site::Count});
    }

    void landmark(const Address& a) {
        turns = a.facing;
        add({(frontage - a.width) * 0.5f, 0, a.width, a.depth}, &a);
        const Vec door = world({frontage * 0.5f, doorInset - setback, 0, 0}).center();
        city.places[static_cast<int>(a.id)] = {a.id, door, a.name, district};
        // Secondary frontage on the far street, with a loading lane behind
        // the main building. Leave the gardens and public plazas unobstructed.
        switch (a.id) {
        case Site::Depot: case Site::Bakery: case Site::Printshop:
        case Site::TeaHouse: case Site::Workshop: case Site::Station:
            // Keep the view across the dispatch roof open from the south.
            add({0, 25, 14, 10}, nullptr, a.id == Site::Depot);
            add({20, 25, 15, 10}, nullptr, a.id == Site::Depot);
            break;
        default: break;
        }
    }

    void fill(char shape) {
        const float u = static_cast<float>((key >> 3) % 5);
        const float v = static_cast<float>((key >> 7) % 5);
        const float x = 13 + u, y = 13 + v;
        switch (shape) {
        case 'q':
            add({0, 0, x, y});
            add({x + 5, 0, 30 - x, y});
            add({0, y + 5, x, 30 - y});
            add({x + 5, y + 5, 30 - x, 30 - y});
            break;
        case 't':
            add({u, 0, 31, y});
            add({0, y + 6, x, 29 - y});
            add({x + 5, y + 6, 30 - x, 29 - y});
            break;
        case 'h':
            add({0, v, 13, 30});
            add({21, 0, 14, 30 + u});
            break;
        case 'v':
            add({1, 0, 14, 16 + v});
            add({21, 18 - u, 14, 17 + u});
            break;
        case 'c':
            add({0, 0, 35, 10});
            add({0, 15, 10, 20 - v});
            add({25, 15, 10, 20 - u});
            break;
        case 'f': add({0, v, 24 + u, 27}); break;
        case 's': add({5 + u, 3, 21, 21 + v}); break;
        default: break; // Green space
        }
    }
};

int zone(float v) { return v < grid(4) ? 0 : v < grid(8) ? 1 : 2; }

} // namespace

bool parkBlock(int column, int row) {
    return column >= 0 && column < blocks && row >= 0 && row < blocks && plan[row][column] == 'p';
}

District districtAt(Vec pos) { return districts[zone(pos.y)][zone(pos.x)]; }

std::string_view districtName(District id) {
    switch (id) {
    case District::Harbor: return "Harbor";
    case District::Medina: return "Medina";
    case District::Gardens: return "Gardens";
    case District::Foundry: return "Foundry";
    case District::University: return "University";
    case District::Heights: return "Heights";
    case District::Market: return "Market";
    case District::Civic: return "Civic";
    case District::Corniche: return "Corniche";
    }
    return "Safira";
}

bool onRoad(Vec p) {
    constexpr float half = roadWidth * 0.5f;
    constexpr float low = grid(0) - half, high = grid(blocks) + half;
    if (!(p.x >= low && p.y >= low && p.x <= high && p.y <= high)) return false;
    auto offset = [](float v) {
        const float lane = std::round((v - margin) / pitch);
        return std::abs(v - margin - pitch * lane);
    };
    return offset(p.x) <= half || offset(p.y) <= half;
}

City makeCity() {
    City city;
    city.buildings.reserve(blocks * blocks * 3);
    for (int y = 0; y < blocks; ++y) {
        for (int x = 0; x < blocks; ++x) {
            const int index = y * blocks + x;
            city.blockBegin[index] = static_cast<int>(city.buildings.size());
            const Vec origin{grid(x) + setback, grid(y) + setback};
            const auto key = mix(0x5af1u + static_cast<std::uint32_t>(index));
            Block block{city, origin, districtAt(origin), key, static_cast<int>(key % 4)};
            if (plan[y][x] == '#') {
                for (const Address& a : addresses) {
                    if (a.column == x && a.row == y) block.landmark(a);
                }
            } else {
                block.fill(plan[y][x]);
            }
        }
    }
    city.blockBegin.back() = static_cast<int>(city.buildings.size());
    return city;
}

} // namespace safira

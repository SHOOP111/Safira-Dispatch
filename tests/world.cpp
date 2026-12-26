#include "check.hpp"
#include "safira/world.hpp"

#include <limits>

namespace {

float routeLength(const std::vector<safira::Vec>& path) {
    float total = 0;
    for (std::size_t i = 1; i < path.size(); ++i) total += safira::distance(path[i - 1], path[i]);
    return total;
}

bool routeClear(const safira::City& city, const std::vector<safira::Vec>& path, float radius) {
    for (const auto& point : path) if (!safira::clear(city, point, radius)) return false;
    for (std::size_t i = 1; i < path.size(); ++i) {
        const auto delta = path[i] - path[i - 1];
        auto moved = safira::slide(city, path[i - 1], delta, radius);
        if (safira::distance(moved, path[i]) > 0.005f) return false;
    }
    return true;
}

} // namespace

void testWorld() {
    using namespace safira;
    const City city = makeCity();
    CHECK(city.buildings.size() > 120);
    CHECK(city.blockBegin.front() == 0);
    CHECK(city.blockBegin.back() == static_cast<int>(city.buildings.size()));
    int landmarks = 0;
    for (int row = 0; row < blocks; ++row) {
        for (int col = 0; col < blocks; ++col) {
            const int begin = city.blockBegin[row * blocks + col];
            const int end = city.blockBegin[row * blocks + col + 1];
            CHECK(begin >= 0 && begin <= end && end <= static_cast<int>(city.buildings.size()));
            CHECK(parkBlock(col, row) == (begin == end));
            for (int i = begin; i < end; ++i) {
                const Building& building = city.buildings[i];
                CHECK(building.box.x >= grid(col) + 10.4f);
                CHECK(building.box.y >= grid(row) + 10.4f);
                CHECK(building.box.x + building.box.w <= grid(col + 1) - 10.4f);
                CHECK(building.box.y + building.box.h <= grid(row + 1) - 10.4f);
                CHECK(building.height > 0);
                CHECK(building.seed >= 0);
                CHECK(building.district == districtAt(building.box.center()));
                CHECK(!clear(city, building.box.center(), 0));
                if (building.site != Site::Count) ++landmarks;
                for (int j = begin; j < i; ++j) {
                    const Rect a = building.box, b = city.buildings[j].box;
                    CHECK(a.x >= b.x + b.w || b.x >= a.x + a.w ||
                          a.y >= b.y + b.h || b.y >= a.y + a.h);
                }
            }
        }
    }
    CHECK(landmarks == static_cast<int>(Site::Count));

    for (int i = 0; i < static_cast<int>(Site::Count); ++i) {
        const auto& place = city.at(static_cast<Site>(i));
        CHECK(place.id == static_cast<Site>(i));
        CHECK(!place.name.empty());
        CHECK(place.pos.x >= 0 && place.pos.x <= extent);
        CHECK(place.pos.y >= 0 && place.pos.y <= extent);
        CHECK(place.district == districtAt(place.pos));
        CHECK(!onRoad(place.pos));
        CHECK(clear(city, place.pos, 2.0f));
        const auto landmark = std::find_if(city.buildings.begin(), city.buildings.end(),
            [&](const Building& b) { return b.site == place.id; });
        CHECK(landmark != city.buildings.end());
        const Rect wall = landmark->box;
        const Vec facing = unit(place.pos - wall.center());
        const Vec threshold = place.pos - facing * 2.25f;
        CHECK(wall.contains(threshold));
        CHECK(!wall.contains(threshold + facing * 0.01f));
        CHECK(onRoad(place.pos + facing * 3.15f));
        CHECK(route(city, place.pos, place.pos + Vec{0.05f, 0.05f}).size() >= 2);
    }

    CHECK(districtAt({grid(1), grid(1)}) == District::Heights);
    CHECK(districtAt({grid(5), grid(5)}) == District::Civic);
    CHECK(districtAt({grid(10), grid(10)}) == District::Corniche);
    CHECK(districtName(District::Harbor) == "Harbor");
    CHECK(parkBlock(1, 1));
    CHECK(parkBlock(6, 6));
    CHECK(!parkBlock(0, 0));
    CHECK(!parkBlock(-1, 0) && !parkBlock(1, blocks));

    CHECK(onRoad({grid(0), grid(0)}));
    CHECK(onRoad({grid(6) + 4.5f, grid(5)}));
    CHECK(!onRoad({grid(6) + roadWidth, grid(5) + roadWidth}));
    CHECK(!onRoad({std::numeric_limits<float>::quiet_NaN(), grid(5)}));
    CHECK(!clear(city, {-1, 2}, 0));
    CHECK(!clear(city, {extent + 1, 2}, 0));
    CHECK(clear(city, {0, 2}, 0));
    CHECK(!clear(city, {0, 2}, 0.35f));

    const Vec depot = city.at(Site::Depot).pos;
    const Vec lighthouse = city.at(Site::Lighthouse).pos;
    const auto path = route(city, depot, lighthouse);
    CHECK(path.size() >= 4);
    CHECK(distance(path.front(), depot) < 0.01f);
    CHECK(distance(path.back(), lighthouse) < 0.01f);
    CHECK(routeLength(path) < distance(depot, lighthouse) * 2.6f);
    CHECK(routeClear(city, path, 0.35f));

    // Every pair of named locations should be reached without crossing a
    // footprint, including the short pedestrian legs into each doorway.
    for (const Place& from : city.places) for (const Place& to : city.places) {
        const auto found = route(city, from.pos, to.pos);
        const auto walked = route(city, from.pos, to.pos, true);
        CHECK(!found.empty() && !walked.empty());
        CHECK(distance(found.front(), from.pos) == 0);
        CHECK(distance(found.back(), to.pos) == 0);
        CHECK(distance(walked.front(), from.pos) == 0);
        CHECK(distance(walked.back(), to.pos) == 0);
        if (from.id == to.id) {
            CHECK(found.size() == 1 && walked.size() == 1);
            continue;
        }
        CHECK(found.size() >= 2);
        CHECK(routeClear(city, found, 1.5f));
        CHECK(routeClear(city, walked, 0.35f));
        // Walkers cross only on marked stripes. Every leg keeps one
        // coordinate on the sidewalk, clear of the parked car at each door.
        for (std::size_t i = 1; i < walked.size(); ++i) {
            const Vec a = walked[i-1], b = walked[i];
            CHECK(a.x == b.x || a.y == b.y);
            const float fixed = a.x == b.x ? a.x : a.y;
            CHECK(std::abs(std::remainder(fixed - margin, pitch)) == 8.25f);
        }
        // At worst use both doors' nearest streets and one extra block
        // for a cross street when approaching from a parallel road.
        const Vec offset = to.pos - from.pos;
        CHECK(routeLength(found) <= std::abs(offset.x) + std::abs(offset.y) + pitch + 33.0f);
        CHECK(routeLength(walked) <= std::abs(offset.x) + std::abs(offset.y) + 39.5f);
    }

    const auto firstWalk = route(city, depot, city.at(Site::Fountain).pos, true);
    CHECK(firstWalk.size() == 4 && firstWalk[1].x > depot.x && firstWalk[1].y == depot.y);
    const Vec door = depot - Vec{0, 1.4f}; // Just outside the driver's car.
    const auto afterExit = route(city, door, city.at(Site::Mosque).pos, true);
    CHECK(afterExit.size() >= 4 && distance(afterExit[1], depot) < 0.01f);

    // Keep heading east at consecutive intersections when several streets
    // offer the same distance to the southeast. Never point back at a
    // recently passed junction during the approach.
    for (int x = 2; x <= 9; ++x) {
        for (float dx : {-3.f, 0.f, 3.f}) {
            const Vec lane{grid(x) + dx, grid(6) + 2.05f};
            const auto drive = route(city, lane, lighthouse, false, {20, 0});
            CHECK(drive.size() >= 2 && routeClear(city, drive, 1.5f));
            CHECK(drive[1].x == grid(11) && drive[1].y == grid(6));
        }
    }

    // Every junction has clear approaches, including the perimeter roads.
    for (int y = 0; y <= blocks; ++y) {
        for (int x = 0; x <= blocks; ++x) {
            const Vec start{grid(x), grid(y)};
            CHECK(onRoad(start) && clear(city, start, roadWidth * 0.5f));
            for (const Vec step : {Vec{pitch, 0}, Vec{0, pitch}}) {
                const Vec finish = start + step;
                if (finish.x > grid(blocks) || finish.y > grid(blocks)) continue;
                const auto link = route(city, start, finish);
                CHECK(link.size() == 2 && routeLength(link) == pitch);
                CHECK(routeClear(city, link, roadWidth * 0.5f));
            }
        }
    }

    // The service lane behind Dispatch and a custom pin beside the seawall.
    const Vec alley{grid(5) + pitch / 2, grid(6) + 31.5f};
    const Vec quay{grid(10), extent - 1};
    const auto footpath = route(city, alley, quay, true);
    CHECK(footpath.size() >= 2 && routeClear(city, footpath, 0.35f));
    CHECK(route(city, depot, city.buildings.front().box.center()).empty());
    const Vec stopped = slide(city, {grid(1), grid(blocks)}, {20, 300}, 1.5f);
    CHECK(distance(stopped, {grid(1) + 20, extent - 1.5f}) < 0.01f);
    CHECK(clear(city, stopped, 1.5f));

    // A custom scene also exercises the unindexed building fallback. A
    // fast move hits the near face even when the endpoint is past the wall.
    City courtyard;
    courtyard.buildings.push_back({{100, 100, 10, 10}});
    CHECK(clear(courtyard, {99, 99}, 1.3f));
    CHECK(!clear(courtyard, {99, 99}, 1.5f));
    const Vec pushed = slide(courtyard, {80, 102}, {100, 5}, 2);
    CHECK(distance(pushed, {98, 107}) < 0.01f);
    CHECK(clear(courtyard, pushed, 2));
    const Vec repaired = slide(courtyard, {100.1f, 104}, {}, 0.35f);
    CHECK(clear(courtyard, repaired, 0.35f) && repaired.x < 100);
}

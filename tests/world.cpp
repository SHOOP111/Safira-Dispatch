#include "check.hpp"
#include "safira/world.hpp"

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
        if (safira::route(city, path[i - 1], path[i]).empty()) return false;
        auto moved = safira::slide(city, path[i - 1], delta, radius);
        if (safira::distance(moved, path[i]) > 0.15f) return false;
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
    for (int i = 0; i < static_cast<int>(Site::Count); ++i) {
        const auto& place = city.at(static_cast<Site>(i));
        CHECK(place.id == static_cast<Site>(i));
        CHECK(!place.name.empty());
        CHECK(place.pos.x >= 0 && place.pos.x <= extent);
        CHECK(place.pos.y >= 0 && place.pos.y <= extent);
        CHECK(clear(city, place.pos, 1.0f));
        CHECK(route(city, place.pos, place.pos + Vec{0.05f, 0.05f}).size() >= 2);
    }

    CHECK(districtAt({grid(1), grid(1)}) == District::Heights);
    CHECK(districtAt({grid(5), grid(5)}) == District::Civic);
    CHECK(districtAt({grid(10), grid(10)}) == District::Corniche);
    CHECK(districtName(District::Harbor) == "Harbor");
    CHECK(parkBlock(0, 1));
    CHECK(!parkBlock(0, 0));

    CHECK(onRoad({grid(0), grid(0)}));
    CHECK(onRoad({grid(6) + 4.5f, grid(5)}));
    CHECK(!onRoad({grid(6) + roadWidth, grid(5) + roadWidth}));
    CHECK(!clear(city, {-1, 2}, 0));
    CHECK(!clear(city, {extent + 1, 2}, 0));

    const Vec depot = city.at(Site::Depot).pos;
    const Vec lighthouse = city.at(Site::Lighthouse).pos;
    const auto path = route(city, depot, lighthouse);
    CHECK(path.size() >= 4);
    CHECK(distance(path.front(), depot) < 0.01f);
    CHECK(distance(path.back(), lighthouse) < 0.01f);
    CHECK(routeLength(path) < distance(depot, lighthouse) * 2.6f);
    CHECK(routeClear(city, path, 1.0f));

    const Vec wall = {grid(4) + 11.0f, grid(4) + 25.0f};
    const Vec pushed = slide(city, wall, {24, -13}, 1.0f);
    CHECK(clear(city, pushed, 1.0f));
    CHECK(pushed.x >= 1 && pushed.y >= 1);
    CHECK(pushed.x <= extent - 1 && pushed.y <= extent - 1);
}

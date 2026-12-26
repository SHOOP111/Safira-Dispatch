#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace safira {

constexpr float pi = 3.14159265358979323846f;
struct Vec {
    float x{}, y{};
    constexpr Vec operator+(Vec b) const { return {x + b.x, y + b.y}; }
    constexpr Vec operator-(Vec b) const { return {x - b.x, y - b.y}; }
    constexpr Vec operator-() const { return {-x,-y}; }
    constexpr Vec operator*(float k) const { return {x*k, y*k}; }
    constexpr Vec operator/(float k) const { return {x/k, y/k}; }
    constexpr Vec& operator+=(Vec b) { return *this = *this + b; }
    constexpr Vec& operator-=(Vec b) { return *this = *this - b; }
    constexpr Vec& operator*=(float k) { return *this = *this * k; }
};
inline constexpr Vec operator*(float k, Vec v) { return v*k; }
inline constexpr float dot(Vec a, Vec b) { return a.x*b.x+a.y*b.y; }
inline constexpr float lengthSq(Vec v) { return dot(v,v); }
inline float length(Vec v) { return std::sqrt(lengthSq(v)); }
inline float distance(Vec a, Vec b) { return length(a-b); }
inline Vec unit(Vec a) { const float n=length(a); return n>0.00001f ? a/n : Vec{}; }
inline Vec direction(float yaw) { return {std::cos(yaw),std::sin(yaw)}; }
inline constexpr Vec right(Vec v) { return {-v.y,v.x}; }
struct Rect {
    float x{},y{},w{},h{};
    constexpr Vec center() const { return {x+w*0.5f,y+h*0.5f}; }
    constexpr bool contains(Vec p) const { return p.x>=x && p.y>=y && p.x<=x+w && p.y<=y+h; }
};
enum class District { Harbor, Medina, Gardens, Foundry, University, Heights, Market, Civic, Corniche };
enum class Site { Depot, Mosque, Clinic, Archive, Bakery, Pier, Workshop, School, Garden, Souk, Station, Observatory, Council, Printshop, Lighthouse, Warehouse, Fountain, Library, Bridge, TeaHouse, Orchard, Museum, Stadium, Terminal, Count };
enum class BuildingKind { House, Shop, Office, Factory, Mosque, Tower, Hall, Warehouse, Villa, Landmark };
struct Building {
    Rect box;
    float height{};
    BuildingKind kind{};
    District district{};
    int seed{};
    Site site{Site::Count};
};
struct Place {
    Site id{};
    Vec pos;
    std::string name;
    District district{};
};
constexpr int blocks = 12;
constexpr float pitch = 56.0f, roadWidth = 13.0f, margin = 18.0f;
constexpr float extent = 2*margin+blocks*pitch;
constexpr float grid(int n) { return margin+pitch*n; }
struct City {
    std::vector<Building> buildings;
    std::array<Place,static_cast<int>(Site::Count)> places;
    std::array<int,blocks*blocks+1> blockBegin{};
    const Place& at(Site id) const { return places.at(static_cast<int>(id)); }
};
City makeCity();
District districtAt(Vec pos);
std::string_view districtName(District id);
bool onRoad(Vec p);
bool clear(const City&, Vec p, float radius);
Vec slide(const City&, Vec from, Vec displacement, float radius);
std::vector<Vec> route(const City&, Vec from, Vec to, bool walking = false, Vec velocity = {});

enum class Model { Compact, Taxi, Van, Pickup, Coupe, Wagon, Count };
struct Car {
    Vec pos{}, vel{};
    float yaw{}, steer{}, damage{}, roll{}, wheel{};
    Model model{Model::Compact};
    int paint{};
    bool braking{}, parked{true};
};
struct Player {
    Vec pos{}, vel{};
    float yaw{}, stride{};
    int car{-1};
    int money{120}, reputation{};
    int engine{}, grip{}, armor{};
};
struct Controls {
    Vec move{};
    bool sprint{}, brake{}, horn{}, enter{};
};
struct Motion {
    float impact{}, skid{};
    bool entered{}, exited{};
    std::string hint;
};
struct Ped {
    Vec pos{}, vel{};
    float yaw{}, stride{};
    int style{};
};
struct Driver {
    int column{}, row{}, heading{}, turn{};
    float progress{}, cruise{}, wait{};
    unsigned trip{};
    bool committed{};
};
struct Walker {
    Vec target{};
    float pace{}, pause{}, attention{};
    int heading{};
    unsigned trip{};
    bool crossing{};
};
struct Life {
    std::vector<Car> traffic;
    std::vector<Ped> people;
    std::vector<Driver> drivers;
    std::vector<Walker> walkers;
};
std::vector<Car> parkCars(const City&);
Motion movePlayer(const City&, Player&, std::vector<Car>&, Life&, const Controls&, float wet, float dt);
void populate(const City&, Life&);
void live(const City&, Life&, const Player&, const std::vector<Car>&, float seconds, float dt, bool horn);
bool greenLight(int column, int row, bool eastWest, float seconds);

enum class Guidance { Story, Job, Pin };
struct Target {
    Vec pos{};
    std::string title, detail;
    bool active{};
    Guidance guidance{Guidance::Story};
};
struct Talk {
    std::string speaker, text;
    std::vector<std::string> choices;
};
} // namespace safira

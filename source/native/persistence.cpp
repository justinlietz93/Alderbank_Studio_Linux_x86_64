#include "world.hpp"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <limits>
#include <memory>
#include <set>
#include <stdexcept>

// json-c owns the JSON tree. These declarations are the public C ABI subset
// used here, so building from the archive only requires the runtime library.
extern "C" {
struct json_object;
struct json_tokener;
struct json_object_iterator { const void* opaque; };
enum json_type { json_type_null, json_type_boolean, json_type_double, json_type_int,
                 json_type_object, json_type_array, json_type_string };
json_tokener* json_tokener_new_ex(int);
void json_tokener_set_flags(json_tokener*, int);
void json_tokener_free(json_tokener*);
json_object* json_tokener_parse_ex(json_tokener*, const char*, int);
int json_tokener_get_error(json_tokener*);
size_t json_tokener_get_parse_end(json_tokener*);
int json_object_put(json_object*);
json_type json_object_get_type(const json_object*);
int json_object_get_boolean(const json_object*);
double json_object_get_double(const json_object*);
const char* json_object_get_string(json_object*);
int json_object_get_string_len(const json_object*);
int json_object_object_get_ex(const json_object*, const char*, json_object**);
json_object_iterator json_object_iter_begin(json_object*);
json_object_iterator json_object_iter_end(const json_object*);
int json_object_iter_equal(const json_object_iterator*, const json_object_iterator*);
void json_object_iter_next(json_object_iterator*);
const char* json_object_iter_peek_name(const json_object_iterator*);
json_object* json_object_iter_peek_value(const json_object_iterator*);
size_t json_object_array_length(const json_object*);
json_object* json_object_array_get_idx(const json_object*, size_t);
json_object* json_object_new_object();
json_object* json_object_new_array();
json_object* json_object_new_string_len(const char*, int);
json_object* json_object_new_int64(int64_t);
json_object* json_object_new_boolean(int);
json_object* json_object_new_double(double);
int json_object_object_add(json_object*, const char*, json_object*);
int json_object_array_add(json_object*, json_object*);
const char* json_object_to_json_string_ext(json_object*, int);
}

namespace bw {
namespace {
using Json = json_object;
struct JsonOwner { void operator()(Json* value) const { json_object_put(value); } };
using Document = std::unique_ptr<Json, JsonOwner>;
constexpr size_t maxSaveBytes = 16 * 1024 * 1024;
constexpr Tick maxTick = (Tick(1) << 53) - 1024; // Exact in the legacy JS format.
constexpr int strictUtf8Json = 0x01 | 0x10;

[[noreturn]] void invalid(const std::string& what) {
    throw std::runtime_error("Invalid Bellwether save (" + what + ").");
}
// Some json-c builds reject literal multibyte characters in strict mode.
// Escape Unicode scalar values inside JSON strings before the strict parse.
// Invalid UTF-8 and invalid escapes must still reject the entire save.
std::string escapeUnicode(const std::string& bytes) {
    std::string result;
    result.reserve(bytes.size());
    auto escapeUnit = [&](unsigned unit) {
        constexpr char digit[] = "0123456789abcdef";
        result += "\\u";
        for (int shift : {12,8,4,0}) result += digit[(unit >> shift) & 15];
    };
    bool inString = false, escaped = false;
    for (size_t i = 0; i < bytes.size();) {
        unsigned lead = static_cast<unsigned char>(bytes[i++]);
        if (lead < 128) {
            result += static_cast<char>(lead);
            if (escaped) escaped = false;
            else if (lead == '"') inString = !inString;
            else if (inString && lead == '\\') escaped = true;
            continue;
        }
        if (!inString || escaped || lead < 0xc2 || lead > 0xf4) invalid("JSON text");
        int tails = lead < 0xe0 ? 1 : lead < 0xf0 ? 2 : 3;
        unsigned scalar = lead & (0x7f >> (tails + 1));
        for (int n=0; n<tails; ++n) {
            if (i == bytes.size()) invalid("UTF-8");
            unsigned tail = static_cast<unsigned char>(bytes[i++]);
            if ((tail & 0xc0) != 0x80) invalid("UTF-8");
            scalar = (scalar << 6) | (tail & 0x3f);
        }
        if ((tails==2 && scalar<0x800) || (tails==3 && scalar<0x10000) ||
            (scalar>=0xd800 && scalar<=0xdfff) || scalar>0x10ffff) invalid("UTF-8");
        if (scalar <= 0xffff) escapeUnit(scalar);
        else {
            scalar -= 0x10000;
            escapeUnit(0xd800 + (scalar >> 10));
            escapeUnit(0xdc00 + (scalar & 0x3ff));
        }
    }
    return result;
}
void requireType(Json* value, json_type type, const std::string& field) {
    if (!value || json_object_get_type(value) != type) invalid(field);
}
Json* field(Json* record, const char* name) {
    Json* result = nullptr;
    if (!json_object_object_get_ex(record, name, &result)) invalid(name);
    return result;
}
Json* optional(Json* record, const char* name) {
    Json* result = nullptr;
    json_object_object_get_ex(record, name, &result);
    return result;
}
bool present(Json* record, const char* name) {
    Json* ignored = nullptr;
    return json_object_object_get_ex(record, name, &ignored);
}
std::string readString(Json* value, const char* name) {
    requireType(value, json_type_string, name);
    return {json_object_get_string(value), size_t(json_object_get_string_len(value))};
}
double number(Json* value, double low, double high, const char* name) {
    if (!value) invalid(name);
    const auto type = json_object_get_type(value);
    if (type != json_type_int && type != json_type_double) invalid(name);
    const double result = json_object_get_double(value);
    if (!std::isfinite(result) || result < low || result > high) invalid(name);
    return result;
}
Tick integer(Json* value, Tick low, Tick high, const char* name) {
    const double result = number(value, static_cast<double>(low), static_cast<double>(high), name);
    if (std::trunc(result) != result) invalid(name);
    return static_cast<Tick>(result);
}
int small(Json* record, const char* key, int low, int high) {
    return static_cast<int>(integer(field(record, key), low, high, key));
}
template<class F>
void eachField(Json* record, const char* name, F visit) {
    requireType(record, json_type_object, name);
    auto iter = json_object_iter_begin(record);
    const auto end = json_object_iter_end(record);
    for (; !json_object_iter_equal(&iter, &end); json_object_iter_next(&iter)) {
        visit(std::string(json_object_iter_peek_name(&iter)), json_object_iter_peek_value(&iter));
    }
}
Inventory readInventory(Json* value, bool shelf = false) {
    Inventory values;
    size_t total = 0;
    eachField(value, "inventory", [&](const std::string& item, Json* stack) {
        if (!names.count(item)) invalid("unknown inventory item");
        requireType(stack, json_type_array, "inventory stack");
        const size_t size = json_object_array_length(stack);
        total += size;
        if (shelf && total > STORE_CAPACITY) invalid("cabin shelves over capacity");
        auto& qualities = values[item];
        qualities.reserve(size);
        for (size_t i = 0; i < size; ++i) {
            auto* entry=json_object_array_get_idx(stack,i);
            if(entry && json_object_get_type(entry)==json_type_object && item=="fish"){
                const double q=number(field(entry,"quality"),1,double(maxTick),"fish quality");
                qualities.emplace_back(q,small(entry,"exposure",1,ROAST_DOSE-1));
            }else qualities.emplace_back(number(entry,1,double(maxTick),"item quality"));
        }
    });
    return values;
}
int coord(const char* first, const char* last, int limit) {
    int n = -1;
    const auto parsed = std::from_chars(first, last, n);
    if (parsed.ec != std::errc{} || parsed.ptr != last || n < 0 || n >= limit ||
        (last-first > 1 && *first == '0')) invalid("tile coordinate");
    return n;
}
Point coordinates(const std::string& key) {
    const auto comma = key.find(',');
    if (comma == std::string::npos) invalid("tile coordinate");
    const char* start = key.data();
    return {coord(start,start+comma,W), coord(start+comma+1,start+key.size(),H)};
}
void readTile(World& world, const std::string& key, Json* record) {
    requireType(record, json_type_object, "terrain");
    const auto pos = coordinates(key);
    auto& tile = world.tiles[pos.y * W + pos.x];
    tile.changed = true;
    tile.kind = readString(field(record, "kind"), "terrain kind");
    if (!features.count(tile.kind)) invalid("unknown terrain");
    if (present(record, "ground")) {
        tile.ground = readString(field(record, "ground"), "ground");
        if (tile.ground != "gravel" && tile.ground != "loam" && tile.ground != "sedge") invalid("ground");
    }
    if (present(record, "stump")) {
        auto* stump = field(record, "stump");
        requireType(stump, json_type_boolean, "stump");
        if (tile.kind != "grass" || !json_object_get_boolean(stump)) invalid("stump");
        tile.stump = true;
    }
    if (present(record,"left")) tile.left = small(record, "left", 0, 9);
    if (present(record,"traffic")) tile.traffic = small(record, "traffic", 0, 6);
    // Normal horizons are at most a few dozen turns beyond the clock. Keep
    // malformed future timers within the representable range of UI countdowns.
    const Tick horizon = std::min(maxTick, world.turn + 65535);
    if (auto* n = optional(record, "readyAt")) tile.readyAt = integer(n,0,horizon,"regrowth");
    if (present(record,"burnUntil")) {
        if (tile.kind != "fire") invalid("fuel on non-fire tile");
        tile.burnUntil = integer(field(record,"burnUntil"),0,horizon,"fire timer");
    }
    if (present(record,"ripe")) tile.ripe = integer(field(record,"ripe"),0,horizon,"crop timer");
    if (tile.kind == "furrow" && tile.ripe < 0) invalid("missing crop timer");
    if(present(record,"entrances")){
        if(tile.kind!="cabin") invalid("entrances outside cabin");
        tile.entrances=small(record,"entrances",1,15);
    }
    if(present(record,"floorPlan")){
        if(tile.kind!="cabin")invalid("floor plan outside cabin");
        tile.floorPlan=small(record,"floorPlan",1,99999999);
        int packed=tile.floorPlan;
        for(int side=0;side<4;side++){
            const int extent=packed%100; packed/=100;
            if(extent<44 || extent>76)invalid("floor plan wall distance");
        }
    }
    if(present(record,"fish")){
        if(tile.kind!="fire")invalid("fish outside hearth stones");
        auto* fish=field(record,"fish");
        requireType(fish,json_type_object,"fish on stones");
        tile.fish=PlacedFish{number(field(fish,"quality"),1,double(maxTick),"fish quality"),
                             small(fish,"exposure",0,ROAST_DOSE)};
    }
    if (present(record,"stores")) {
        if (tile.kind != "cabin") invalid("supplies outside cabin");
        tile.stores = readInventory(field(record,"stores"),true);
    }
}
Actor readActor(Json* record) {
    requireType(record,json_type_object,"actor");
    auto* player = field(record,"player");
    requireType(player,json_type_object,"player");
    Actor actor;
    actor.player.x = small(player,"x",0,W-1);
    actor.player.y = small(player,"y",0,H-1);
    actor.player.energy = number(field(player,"energy"),0,100,"energy");
    if (present(player,"stride")) actor.player.stride = small(player,"stride",0,3);
    actor.bag = readInventory(field(record,"bag"));
    eachField(field(record,"marks"), "marks", [&](const std::string& key, Json* value) {
        requireType(value,json_type_boolean,"progress mark");
        actor.marks[key] = json_object_get_boolean(value);
    });
    auto* log = field(record,"log");
    requireType(log,json_type_array,"journal");
    for (size_t i = 0; i < json_object_array_length(log); ++i) {
        actor.log.push_back(readString(json_object_array_get_idx(log,i),"journal line"));
    }
    return actor;
}

Document owned(Json* value) {
    if (!value) throw std::bad_alloc();
    return Document(value);
}
Document object() { return owned(json_object_new_object()); }
Document array() { return owned(json_object_new_array()); }
Document text(const std::string& value) {
    return owned(json_object_new_string_len(value.data(), static_cast<int>(value.size())));
}
Document whole(Tick n) { return owned(json_object_new_int64(n)); }
Document real(double n) {
    if (std::trunc(n) == n && std::abs(n) <= double(maxTick)) return whole(static_cast<Tick>(n));
    return owned(json_object_new_double(n));
}
Document boolean(bool value) { return owned(json_object_new_boolean(value)); }
void put(const Document& parent, const std::string& key, Document child) {
    if (json_object_object_add(parent.get(), key.c_str(), child.get()) != 0) throw std::bad_alloc();
    child.release();
}
void append(const Document& parent, Document child) {
    if (json_object_array_add(parent.get(), child.get()) != 0) throw std::bad_alloc();
    child.release();
}
Document writeFish(const PlacedFish& fish){
    auto record=object();
    put(record,"quality",real(fish.quality));
    put(record,"exposure",whole(fish.exposure));
    return record;
}
Document writeInventory(const Inventory& values) {
    auto result = object();
    for (const auto& [key, qualities] : values) {
        auto stack = array();
        for (const Item& item : qualities){
            if(item.exposure)append(stack,writeFish(item));
            else append(stack,real(item.quality));
        }
        put(result,key,std::move(stack));
    }
    return result;
}
Document writeTile(const Tile& tile) {
    auto record = object();
    put(record,"kind",text(tile.kind));
    if (!tile.ground.empty()) put(record,"ground",text(tile.ground));
    if (tile.stump) put(record,"stump",boolean(true));
    if (tile.left >= 0) put(record,"left",whole(tile.left));
    if (tile.readyAt >= 0) put(record,"readyAt",whole(tile.readyAt));
    if (tile.traffic > 0) put(record,"traffic",whole(tile.traffic));
    if (tile.burnUntil >= 0) put(record,"burnUntil",whole(tile.burnUntil));
    if (tile.ripe >= 0) put(record,"ripe",whole(tile.ripe));
    if (tile.entrances) put(record,"entrances",whole(tile.entrances));
    if (tile.floorPlan) put(record,"floorPlan",whole(tile.floorPlan));
    if (tile.fish) put(record,"fish",writeFish(*tile.fish));
    if (!tile.stores.empty()) put(record,"stores",writeInventory(tile.stores));
    return record;
}
Document writeActor(const Actor& actor) {
    auto record = object();
    auto player = object();
    put(player,"x",whole(actor.player.x));
    put(player,"y",whole(actor.player.y));
    put(player,"energy",real(actor.player.energy));
    if (actor.player.stride != 0) put(player,"stride",whole(actor.player.stride));
    put(record,"player",std::move(player));
    put(record,"bag",writeInventory(actor.bag));
    auto marks = object();
    for (const auto& [key, flag] : actor.marks) put(marks,key,boolean(flag));
    put(record,"marks",std::move(marks));
    auto log = array();
    for (const std::string& line : actor.log) append(log,text(line));
    put(record,"log",std::move(log));
    return record;
}
} // namespace

World restore(const std::string& bytes) {
    if (bytes.empty() || bytes.size() > maxSaveBytes) invalid("file size");
    std::unique_ptr<json_tokener, decltype(&json_tokener_free)> parser(json_tokener_new_ex(32),json_tokener_free);
    if (!parser) throw std::bad_alloc();
    json_tokener_set_flags(parser.get(), strictUtf8Json);
    const auto normalized = escapeUnicode(bytes);
    Document root(json_tokener_parse_ex(parser.get(),normalized.data(),static_cast<int>(normalized.size())));
    if (json_tokener_get_error(parser.get()) || json_tokener_get_parse_end(parser.get()) != normalized.size()) {
        invalid("JSON syntax");
    }
    requireType(root.get(),json_type_object,"world");
    small(root.get(),"version",2,2);
    World world = baseTerrain(small(root.get(),"seed",0,std::numeric_limits<int>::max()));
    world.turn = integer(field(root.get(),"turn"),0,maxTick,"turn");
    world.revision = integer(field(root.get(),"revision"),0,maxTick,"revision");
    eachField(field(root.get(),"patch"), "terrain patch", [&](const std::string& key, Json* tile) {
        readTile(world,key,tile);
    });
    std::set<int> occupied;
    eachField(field(root.get(),"actors"), "actors", [&](const std::string& id, Json* value) {
        if (!validActorId(id)) invalid("actor ID");
        auto actor = readActor(value);
        const int pos = actor.player.y * W + actor.player.x;
        const auto& kind = world.tiles[pos].kind;
        if (kind == "water" || kind == "boulder" || !occupied.insert(pos).second) invalid("actor placement");
        world.actors.emplace(id,std::move(actor));
    });
    if (!world.actors.count(SETTLER)) invalid("missing settler");
    refreshDoorways(world);
    return world;
}

std::string save(const World& world) {
    auto root = object();
    put(root,"version",whole(2));
    put(root,"seed",whole(world.seed));
    put(root,"turn",whole(world.turn));
    put(root,"revision",whole(world.revision));
    auto patch = object();
    for (const auto& tile : world.tiles) {
        if (tile.changed) put(patch, std::to_string(tile.x)+","+std::to_string(tile.y), writeTile(tile));
    }
    put(root,"patch",std::move(patch));
    auto actors = object();
    for (const auto& [id, actor] : world.actors) put(actors,id,writeActor(actor));
    put(root,"actors",std::move(actors));
    const char* encoded = json_object_to_json_string_ext(root.get(),0);
    if (!encoded) throw std::bad_alloc();
    return encoded;
}
} // namespace bw

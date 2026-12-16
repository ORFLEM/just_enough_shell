#include <sdbus-c++/sdbus-c++.h>
#include <nlohmann/json.hpp>
#include <algorithm>
#include <charconv>
#include <chrono>
#include <condition_variable>
#include <iostream>
#include <map>
#include <mutex>
#include <stdexcept>
#include <string>
#include <thread>
#include <type_traits>
#include <utility>
#include <vector>

using Json = nlohmann::json;
using Props = std::map<std::string, sdbus::Variant>;
using Interfaces = std::map<std::string, Props>;
using Objects = std::map<sdbus::ObjectPath, Interfaces>;
using namespace std::chrono_literals;
namespace {
constexpr auto adapterIface = "org.bluez.Adapter1";
constexpr auto deviceIface = "org.bluez.Device1";
constexpr auto batteryIface = "org.bluez.Battery1";
constexpr auto managerIface = "org.freedesktop.DBus.ObjectManager";

template<class T> T get(const Props& props, const std::string& field) {
    auto it = props.find(field);
    return it != props.end() && it->second.containsValueOfType<T>() ? it->second.get<T>() : T{};
}
void emit(const Json& value) {
    std::cout << value.dump(-1, ' ', false, Json::error_handler_t::replace) << std::endl;
}
// 1.x takes std::string, 2.x takes an explicitly constructed ServiceName.
struct BluezDestination {
    template<class T> operator T() const { return T{"org.bluez"}; }
};
auto proxy(sdbus::IConnection& bus, const sdbus::ObjectPath& path) {
    return sdbus::createProxy(bus, BluezDestination{}, path);
}
template<class Bus, class Callback>
void addMatch(Bus& bus, const char* rule, Callback callback, std::vector<sdbus::Slot>& slots) {
    // v2 installs a connection-owned match by default; v1 returns an owning slot.
    if constexpr (std::is_void_v<decltype(bus.addMatch(rule, callback))>)
        bus.addMatch(rule, callback);
    else
        slots.push_back(bus.addMatch(rule, callback));
}
Objects objects(sdbus::IConnection& bus) {
    Objects result;
    proxy(bus, sdbus::ObjectPath{"/"})->callMethod("GetManagedObjects").onInterface(managerIface).storeResultsTo(result);
    return result;
}
sdbus::ObjectPath adapter(const Objects& all) {
    for (const auto& [path, interfaces] : all)
        if (interfaces.contains(adapterIface)) return path;
    throw std::runtime_error("No default controller available");
}
Json devices(const Objects& all, const sdbus::ObjectPath& controller) {
    Json result = Json::array();
    for (const auto& [path, interfaces] : all) {
        const auto device = interfaces.find(deviceIface);
        if (device == interfaces.end() || !path.starts_with(controller + "/")) continue;
        const auto& p = device->second;
        auto mac = get<std::string>(p, "Address");
        if (mac.empty()) continue;
        Json row{{"mac", mac}, {"name", get<std::string>(p,"Name")}, {"icon", get<std::string>(p,"Icon")},
                 {"connected",get<bool>(p,"Connected")},{"paired",get<bool>(p,"Paired")},
                 {"bonded",get<bool>(p,"Bonded")},{"trusted",get<bool>(p,"Trusted")}};
        if (auto b = interfaces.find(batteryIface); b != interfaces.end()) {
            auto percentage = get<uint8_t>(b->second,"Percentage");
            if (percentage) row["battery"] = percentage;
        }
        result.push_back(std::move(row));
    }
    return result;
}
Json status(sdbus::IConnection& bus) {
    auto all = objects(bus);
    auto controller = adapter(all);
    const auto& p = all.at(controller).at(adapterIface);
    Json result{{"powered",get<bool>(p,"Powered")},{"devices",devices(all,controller)}};
    if (auto name = get<std::string>(p,"Name"); !name.empty()) result["name"] = name;
    return result;
}
void listen(sdbus::IConnection& snapshotBus) {
    std::mutex mutex;
    std::condition_variable cv;
    using Clock = std::chrono::steady_clock;
    auto due = Clock::time_point::max();
    auto notify = [&](const sdbus::Message&) {
        std::scoped_lock lock(mutex);
        due = Clock::now() + 500ms;
        cv.notify_one();
    };
    std::unique_ptr<sdbus::IConnection> signalBus;
    std::vector<sdbus::Slot> slots;
    try {
        signalBus = sdbus::createSystemBusConnection();
        addMatch(*signalBus, "type='signal',sender='org.bluez',interface='org.freedesktop.DBus.Properties',path_namespace='/org/bluez'", notify, slots);
        addMatch(*signalBus, "type='signal',sender='org.bluez',interface='org.freedesktop.DBus.ObjectManager'", notify, slots);
        signalBus->enterEventLoopAsync();
    } catch (const sdbus::Error&) {
        slots.clear();
        signalBus.reset();
    }
    Json previous;
    while (true) {
        Json current;
        try { current = status(snapshotBus); }
        catch (const std::exception& e) { current = Json{{"error", e.what()}}; }
        if (current != previous) { emit(current); previous = std::move(current); }
        std::unique_lock lock(mutex);
        auto deadline = Clock::now() + 5s;
        while (Clock::now() < std::min(due, deadline)) cv.wait_until(lock, std::min(due, deadline));
        due = Clock::time_point::max();
    }
}
void run(sdbus::IConnection& bus, std::string command, std::string arg) {
    if (command == "listen") { listen(bus); return; }
    if (command == "status") { emit(status(bus)); return; }
    auto all = objects(bus);
    auto controller = adapter(all);
    if (command == "devices") { emit(devices(all,controller)); return; }
    if (command == "power") {
        if (arg != "on" && arg != "off") throw std::runtime_error("usage: jes-bluetooth power <on|off>");
        proxy(bus,controller)->setProperty("Powered").onInterface(adapterIface).toValue(arg == "on");
    } else if (command == "scan") {
        unsigned seconds = 8;
        if (!arg.empty()) {
            const auto [end,error] = std::from_chars(arg.data(),arg.data()+arg.size(),seconds);
            if (end != arg.data()+arg.size() || error != std::errc{}) throw std::runtime_error("invalid scan duration");
        }
        auto p = proxy(bus,controller);
        p->callMethod("StartDiscovery").onInterface(adapterIface);
        std::this_thread::sleep_for(std::chrono::seconds(seconds));
        p->callMethod("StopDiscovery").onInterface(adapterIface);
        emit(devices(objects(bus),controller));
        return;
    } else {
        if (arg.empty()) throw std::runtime_error("mac required");
        auto upper = [](std::string value) {
            for (auto& ch : value) if (ch >= 'a' && ch <= 'z') ch -= ('a' - 'A');
            return value;
        };
        auto it = std::find_if(all.begin(), all.end(), [&](const auto& item) {
            auto d = item.second.find(deviceIface);
            return item.first.starts_with(controller + "/") && d != item.second.end()
                && (item.first == arg || upper(get<std::string>(d->second,"Address")) == upper(arg));
        });
        if (it == all.end()) throw std::runtime_error("Device " + arg + " not available");
        auto p = proxy(bus,it->first);
        if (command == "remove")
            proxy(bus,controller)->callMethod("RemoveDevice").onInterface(adapterIface).withArguments(it->first);
        else if (command == "trust" || command == "untrust")
            p->setProperty("Trusted").onInterface(deviceIface).toValue(command == "trust");
        else if (command == "pair") {
            if (!get<bool>(it->second.at(deviceIface),"Paired")) {
                p->callMethod("Pair").onInterface(deviceIface).withTimeout(90s);
                p->setProperty("Trusted").onInterface(deviceIface).toValue(true);
            }
            p->callMethod("Connect").onInterface(deviceIface).withTimeout(60s);
        } else
            p->callMethod(command == "connect" ? "Connect" : "Disconnect").onInterface(deviceIface).withTimeout(60s);
    }
    emit(Json{{"status","ok"}});
}
}
int main(int argc, char** argv) {
    const std::vector<std::string> valid{"status","listen","devices","connect","disconnect","pair","trust","untrust","remove","power","scan"};
    if (argc < 2) {
        std::cerr << "usage: jes-bluetooth <status|listen|devices|connect|disconnect|pair|trust|untrust|remove|power|scan> ...\n";
        return 2;
    }
    std::string command = argv[1];
    if (std::find(valid.begin(),valid.end(),command) == valid.end()) {
        std::cerr << "jes-bluetooth: unknown command: " << command << '\n';
        return 2;
    }
    try { run(*sdbus::createSystemBusConnection(),command,argc > 2 ? argv[2] : ""); }
    catch (const std::exception& e) { emit(Json{{"error",e.what()}}); return 1; }
}

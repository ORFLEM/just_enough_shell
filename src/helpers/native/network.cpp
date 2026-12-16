#include <NetworkManager.h>
#include <nlohmann/json.hpp>

#include <algorithm>
#include <chrono>
#include <cstring>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace {
using Json = nlohmann::json;
std::string str(const char* p) { return p ? p : ""; }
void emit(const Json& value) {
    std::cout << value.dump(-1, ' ', false, Json::error_handler_t::replace) << std::endl;
}
template<class T> void unref(T* p) { if (p) g_object_unref(p); }
template<class T> using Object = std::unique_ptr<T, decltype(&unref<T>)>;
template<class T> Object<T> object(T* p) { return Object<T>(p, unref<T>); }
void check(GError* error) {
    if (!error) return;
    std::string msg = error->message;
    g_error_free(error);
    throw std::runtime_error(msg);
}
template<class T> std::vector<T*> items(const GPtrArray* array) {
    std::vector<T*> out;
    for (guint i = 0; array && i < array->len; ++i)
        out.push_back(static_cast<T*>(array->pdata[i]));
    return out;
}
std::string ssid(GBytes* bytes) {
    if (!bytes) return {};
    gsize len = 0;
    const auto* data = static_cast<const guint8*>(g_bytes_get_data(bytes, &len));
    std::unique_ptr<char, decltype(&g_free)> name(nm_utils_ssid_to_utf8(data, len), g_free);
    return str(name.get());
}
const char* connection_type(const char* type) {
    if (g_strcmp0(type, NM_SETTING_WIRED_SETTING_NAME) == 0) return "ethernet";
    if (g_strcmp0(type, NM_SETTING_WIRELESS_SETTING_NAME) == 0) return "wifi";
    if (g_strcmp0(type, NM_SETTING_BLUETOOTH_SETTING_NAME) == 0) return "bluetooth";
    return type ? type : "unknown";
}
const char* device_state(NMDeviceState state) {
    switch (state) {
    case NM_DEVICE_STATE_UNMANAGED: return "unmanaged";
    case NM_DEVICE_STATE_UNAVAILABLE: return "unavailable";
    case NM_DEVICE_STATE_DISCONNECTED: return "disconnected";
    case NM_DEVICE_STATE_PREPARE: return "connecting (prepare)";
    case NM_DEVICE_STATE_CONFIG: return "connecting (configuring)";
    case NM_DEVICE_STATE_NEED_AUTH: return "connecting (need authentication)";
    case NM_DEVICE_STATE_IP_CONFIG: return "connecting (getting IP configuration)";
    case NM_DEVICE_STATE_IP_CHECK: return "connecting (checking IP connectivity)";
    case NM_DEVICE_STATE_SECONDARIES: return "connecting (starting secondary connections)";
    case NM_DEVICE_STATE_ACTIVATED: return "connected";
    case NM_DEVICE_STATE_DEACTIVATING: return "deactivating";
    case NM_DEVICE_STATE_FAILED: return "failed";
    default: return "unknown";
    }
}
std::string security(NMAccessPoint* ap) {
    const auto wpa = nm_access_point_get_wpa_flags(ap);
    const auto rsn = nm_access_point_get_rsn_flags(ap);
    std::string result;
    auto add = [&](const char* name) { if (!result.empty()) result += ' '; result += name; };
    if (wpa) add("WPA1");
    if (rsn & (NM_802_11_AP_SEC_KEY_MGMT_PSK | NM_802_11_AP_SEC_KEY_MGMT_802_1X)) add("WPA2");
    if (rsn & (NM_802_11_AP_SEC_KEY_MGMT_SAE | NM_802_11_AP_SEC_KEY_MGMT_EAP_SUITE_B_192)) add("WPA3");
    if (rsn & (NM_802_11_AP_SEC_KEY_MGMT_OWE | NM_802_11_AP_SEC_KEY_MGMT_OWE_TM)) add("OWE");
    if ((wpa | rsn) & NM_802_11_AP_SEC_KEY_MGMT_802_1X) add("802.1X");
    if (result.empty() && (nm_access_point_get_flags(ap) & NM_802_11_AP_FLAGS_PRIVACY)) add("WEP");
    return result.empty() ? "--" : result;
}
template<class T, class Start, class Finish>
T wait_for(NMClient* client, Start start, Finish finish) {
    struct Result { GAsyncResult* reply{}; } result;
    start(+[](GObject*, GAsyncResult* reply, gpointer data) {
        static_cast<Result*>(data)->reply = G_ASYNC_RESULT(g_object_ref(reply));
    }, &result);
    while (!result.reply) g_main_context_iteration(nm_client_get_main_context(client), true);
    auto reply = object(result.reply);
    GError* error = nullptr;
    T out = finish(reply.get(), &error);
    check(error);
    return out;
}

class Network {
public:
    Network() : client_(nullptr, unref<NMClient>) {
        GError* error = nullptr;
        client_.reset(nm_client_new(nullptr, &error));
        check(error);
        if (!client_ || !nm_client_get_nm_running(client_.get()))
            throw std::runtime_error("NetworkManager is not running");
    }
    NMClient* client() const { return client_.get(); }
    auto devices() const { return items<NMDevice>(nm_client_get_devices(client())); }
    auto profiles() const { return items<NMRemoteConnection>(nm_client_get_connections(client())); }
    auto active() const { return items<NMActiveConnection>(nm_client_get_active_connections(client())); }
    bool own(const NMActiveConnection* active, const NMRemoteConnection* profile) const {
        return nm_active_connection_get_connection(const_cast<NMActiveConnection*>(active)) == profile;
    }
    NMRemoteConnection* profile(std::string_view name) const {
        for (auto* p : profiles()) {
            auto* c = NM_CONNECTION(p);
            if (str(nm_connection_get_id(c)) == name || str(nm_connection_get_uuid(c)) == name ||
                str(nm_connection_get_path(c)) == name) return p;
        }
        throw std::runtime_error("unknown connection: " + std::string(name));
    }
    NMDevice* device(std::string_view name) const {
        for (auto* d : devices()) if (str(nm_device_get_iface(d)) == name) return d;
        throw std::runtime_error("unknown device: " + std::string(name));
    }
    Json device_rows() const {
        Json out;
        for (auto* d : devices()) {
            auto* a = nm_device_get_active_connection(d);
            out.push_back({{"device", str(nm_device_get_iface(d))}, {"type", str(nm_device_get_type_description(d))},
                           {"state", device_state(nm_device_get_state(d))},
                           {"connection", a ? str(nm_active_connection_get_id(a)) : ""}});
        }
        return out;
    }
    std::vector<NMDeviceWifi*> radios(std::string_view name = {}) const {
        std::vector<NMDeviceWifi*> out;
        if (!name.empty()) {
            auto* d = device(name);
            if (!NM_IS_DEVICE_WIFI(d)) throw std::runtime_error("device is not Wi-Fi: " + std::string(name));
            out.push_back(NM_DEVICE_WIFI(d));
        } else for (auto* d : devices()) if (NM_IS_DEVICE_WIFI(d)) out.push_back(NM_DEVICE_WIFI(d));
        return out;
    }
    Json wifi(std::string_view name = {}, bool first = false) const {
        std::vector<Json> rows;
        for (auto* d : radios(name)) {
            for (auto* ap : items<NMAccessPoint>(nm_device_wifi_get_access_points(d))) {
                const auto channel = nm_utils_wifi_freq_to_channel(nm_access_point_get_frequency(ap));
                rows.push_back({{"in_use", nm_device_wifi_get_active_access_point(d) == ap},
                    {"ssid", ssid(nm_access_point_get_ssid(ap))}, {"signal", nm_access_point_get_strength(ap)},
                    {"security", security(ap)}, {"channel", channel && channel < 256 ? std::to_string(channel) : "0"}});
            }
            if (first) break;
        }
        std::stable_sort(rows.begin(), rows.end(), [](const Json& a, const Json& b) {
            if (a["in_use"] != b["in_use"]) return a["in_use"].get<bool>();
            return a["signal"].get<int>() > b["signal"].get<int>();
        });
        return rows.empty() ? Json{} : Json(rows);
    }
    Json connections() const {
        Json out;
        for (auto* p : profiles()) {
            auto* c = NM_CONNECTION(p);
            auto* setting = nm_connection_get_setting_connection(c);
            if (!setting) continue;
            std::string dev;
            for (auto* a : active()) if (own(a, p)) {
                for (auto* d : items<NMDevice>(nm_active_connection_get_devices(a))) {
                    if (!dev.empty()) dev += ',';
                    dev += str(nm_device_get_iface(d));
                }
            }
            out.push_back({{"name", str(nm_connection_get_id(c))},
                {"type", connection_type(nm_connection_get_connection_type(c))},
                {"device", dev}, {"autoconnect", static_cast<bool>(nm_setting_connection_get_autoconnect(setting))}});
        }
        return out;
    }
    Json status() const { return {{"devices", device_rows()}, {"wifi", wifi({}, true)}, {"connections", connections()}}; }
    void listen() {
        struct State {
            Network* network;
            std::string last;
            guint timer{};
            void refresh() {
                Json current = network->status();
                auto line = current.dump(-1, ' ', false, Json::error_handler_t::replace);
                if (line != last) { last = std::move(line); std::cout << last << std::endl; }
            }
        } state{this, {}, 0};
        auto* bus = nm_client_get_dbus_connection(client());
        const auto subscription = g_dbus_connection_signal_subscribe(bus, NM_DBUS_SERVICE,
            nullptr, nullptr, nullptr, nullptr, G_DBUS_SIGNAL_FLAGS_NONE,
            +[](GDBusConnection*, const gchar*, const gchar* path, const gchar*, const gchar*, GVariant*, gpointer data) {
                if (!g_str_has_prefix(path, NM_DBUS_PATH)) return;
                auto* s = static_cast<State*>(data);
                if (s->timer) return;
                s->timer = g_timeout_add(400, +[](gpointer data) -> gboolean {
                    auto* s = static_cast<State*>(data);
                    s->timer = 0;
                    s->refresh();
                    return G_SOURCE_REMOVE;
                }, data);
            }, &state, nullptr);
        state.refresh();
        std::unique_ptr<GMainLoop, decltype(&g_main_loop_unref)> loop(g_main_loop_new(nullptr, false), g_main_loop_unref);
        g_main_loop_run(loop.get());
        if (state.timer) g_source_remove(state.timer);
        g_dbus_connection_signal_unsubscribe(bus, subscription);
    }
    void disconnect(NMDevice* d) {
        wait_for<gboolean>(client(), [&](auto cb, auto data) { nm_device_disconnect_async(d, nullptr, cb, data); },
            [&](auto reply, auto err) { return nm_device_disconnect_finish(d, reply, err); });
    }
    void scan(std::string_view dev) {
        for (auto* d : radios(dev))
            wait_for<gboolean>(client(), [&](auto cb, auto data) { nm_device_wifi_request_scan_async(d, nullptr, cb, data); },
                [&](auto reply, auto err) { return nm_device_wifi_request_scan_finish(d, reply, err); });
    }
    void activate(NMConnection* c, NMDevice* d = nullptr, const char* specific_object = nullptr, bool add = false) {
        auto result = object(wait_for<NMActiveConnection*>(client(), [&](auto cb, auto data) {
            if (add) nm_client_add_and_activate_connection_async(client(), c, d, specific_object, nullptr, cb, data);
            else nm_client_activate_connection_async(client(), c, d, specific_object, nullptr, cb, data);
        }, [&](auto reply, auto err) {
            return add ? nm_client_add_and_activate_connection_finish(client(), reply, err)
                       : nm_client_activate_connection_finish(client(), reply, err);
        }));
        bool timed_out = false;
        std::unique_ptr<GSource, decltype(&g_source_unref)> timer(g_timeout_source_new_seconds(90), g_source_unref);
        g_source_set_callback(timer.get(), +[](gpointer data) -> gboolean {
            *static_cast<bool*>(data) = true;
            return G_SOURCE_REMOVE;
        }, &timed_out, nullptr);
        auto* context = nm_client_get_main_context(client());
        g_source_attach(timer.get(), context);
        while (!timed_out && nm_client_get_nm_running(client()) && result &&
               (nm_active_connection_get_state(result.get()) == NM_ACTIVE_CONNECTION_STATE_ACTIVATING ||
                nm_active_connection_get_state(result.get()) == NM_ACTIVE_CONNECTION_STATE_UNKNOWN))
            g_main_context_iteration(context, true);
        g_source_destroy(timer.get());
        if (timed_out) throw std::runtime_error("activation timed out");
        if (!nm_client_get_nm_running(client())) throw std::runtime_error("NetworkManager stopped");
        if (!result || nm_active_connection_get_state(result.get()) != NM_ACTIVE_CONNECTION_STATE_ACTIVATED)
            throw std::runtime_error("NetworkManager did not activate the connection");
    }
    void connect(std::string_view name, std::string_view password, std::string_view dev) {
        NMAccessPoint* best = nullptr;
        NMDeviceWifi* radio = nullptr;
        for (auto* d : radios(dev)) for (auto* ap : items<NMAccessPoint>(nm_device_wifi_get_access_points(d))) {
            if (ssid(nm_access_point_get_ssid(ap)) != name && str(nm_access_point_get_bssid(ap)) != name) continue;
            if (!best || nm_access_point_get_strength(ap) > nm_access_point_get_strength(best)) {
                best = ap; radio = d;
            }
        }
        if (!best) throw std::runtime_error("Wi-Fi network not found: " + std::string(name));
        const auto* ap_path = nm_object_get_path(NM_OBJECT(best));
        for (auto* p : profiles()) {
            auto* w = nm_connection_get_setting_wireless(NM_CONNECTION(p));
            if (w && ssid(nm_setting_wireless_get_ssid(w)) == ssid(nm_access_point_get_ssid(best)) &&
                nm_access_point_connection_valid(best, NM_CONNECTION(p)) && password.empty()) {
                activate(NM_CONNECTION(p), NM_DEVICE(radio), ap_path);
                return;
            }
        }
        auto partial = object(nm_simple_connection_new());
        if (!password.empty()) {
            const auto rsn = nm_access_point_get_rsn_flags(best);
            const auto flags = rsn | nm_access_point_get_wpa_flags(best);
            const bool wep = !flags && (nm_access_point_get_flags(best) & NM_802_11_AP_FLAGS_PRIVACY);
            const char* keymgmt = wep ? "none" : (rsn & NM_802_11_AP_SEC_KEY_MGMT_SAE) ? "sae" : "wpa-psk";
            if (!wep && !(flags & (NM_802_11_AP_SEC_KEY_MGMT_PSK | NM_802_11_AP_SEC_KEY_MGMT_SAE)))
                throw std::runtime_error("this network needs a configured NetworkManager profile");
            auto* sec = nm_setting_wireless_security_new();
            g_object_set(sec, NM_SETTING_WIRELESS_SECURITY_KEY_MGMT, keymgmt,
                wep ? NM_SETTING_WIRELESS_SECURITY_WEP_KEY0 : NM_SETTING_WIRELESS_SECURITY_PSK,
                std::string(password).c_str(), nullptr);
            nm_connection_add_setting(partial.get(), sec);
        }
        activate(partial.get(), NM_DEVICE(radio), ap_path, true);
    }
    void down(NMRemoteConnection* p) {
        for (auto* a : active()) if (own(a, p)) {
            wait_for<gboolean>(client(), [&](auto cb, auto data) { nm_client_deactivate_connection_async(client(), a, nullptr, cb, data); },
                [&](auto reply, auto err) { return nm_client_deactivate_connection_finish(client(), reply, err); });
            return;
        }
        throw std::runtime_error("connection is not active");
    }
    void forget(NMRemoteConnection* p) {
        wait_for<gboolean>(client(), [&](auto cb, auto data) { nm_remote_connection_delete_async(p, nullptr, cb, data); },
            [&](auto reply, auto err) { return nm_remote_connection_delete_finish(p, reply, err); });
    }
    void hostname(const char* name) {
        wait_for<gboolean>(client(), [&](auto cb, auto data) { nm_client_save_hostname_async(client(), name, nullptr, cb, data); },
            [&](auto reply, auto err) { return nm_client_save_hostname_finish(client(), reply, err); });
    }
    void commit(NMRemoteConnection* p) {
        wait_for<gboolean>(client(), [&](auto cb, auto data) { nm_remote_connection_commit_changes_async(p, true, nullptr, cb, data); },
            [&](auto reply, auto err) { return nm_remote_connection_commit_changes_finish(p, reply, err); });
    }
private:
    Object<NMClient> client_;
};

bool boolean(std::string_view value) {
    if (value == "yes" || value == "true" || value == "1" || value == "on") return true;
    if (value == "no" || value == "false" || value == "0" || value == "off") return false;
    throw std::runtime_error("invalid boolean: " + std::string(value));
}
std::string format(GVariant* v) {
    if (g_variant_is_of_type(v, G_VARIANT_TYPE_STRING)) return g_variant_get_string(v, nullptr);
    if (g_variant_is_of_type(v, G_VARIANT_TYPE_BOOLEAN)) return g_variant_get_boolean(v) ? "yes" : "no";
    if (g_variant_is_of_type(v, G_VARIANT_TYPE_STRING_ARRAY)) {
        GVariantIter iter;
        const char* s = nullptr;
        std::string out;
        g_variant_iter_init(&iter, v);
        while (g_variant_iter_next(&iter, "&s", &s)) { if (!out.empty()) out += ','; out += s; }
        return out;
    }
    if (g_variant_is_of_type(v, G_VARIANT_TYPE_BYTESTRING)) {
        gsize len = 0;
        const auto* bytes = static_cast<const char*>(g_variant_get_fixed_array(v, &len, 1));
        return len ? std::string(bytes, len) : "";
    }
    std::unique_ptr<char, decltype(&g_free)> form(g_variant_print(v, false), g_free);
    return str(form.get());
}
Json describe(NMRemoteConnection* p) {
    std::unique_ptr<GVariant, decltype(&g_variant_unref)> all(
        nm_connection_to_dbus(NM_CONNECTION(p), NM_CONNECTION_SERIALIZE_WITH_NON_SECRET), g_variant_unref);
    Json out = Json::object();
    GVariantIter sections;
    g_variant_iter_init(&sections, all.get());
    const char* section = nullptr;
    GVariant* props = nullptr;
    while (g_variant_iter_next(&sections, "{&s@a{sv}}", &section, &props)) {
        GVariantIter properties;
        g_variant_iter_init(&properties, props);
        const char* prop = nullptr;
        GVariant* value = nullptr;
        while (g_variant_iter_next(&properties, "{&sv}", &prop, &value)) {
            out[std::string(section) + '.' + prop] = format(value);
            g_variant_unref(value);
        }
        g_variant_unref(props);
    }
    return out;
}
std::vector<std::string> split_list(std::string_view text) {
    std::vector<std::string> out;
    while (!text.empty()) {
        auto end = text.find(',');
        auto item = text.substr(0, end);
        auto first = item.find_first_not_of(" \t");
        if (first != item.npos) out.emplace_back(item.substr(first, item.find_last_not_of(" \t") - first + 1));
        if (end == text.npos) break;
        text.remove_prefix(end + 1);
    }
    return out;
}
void modify(NMConnection* c, std::string key, std::string value) {
    char operation = '=';
    if (!key.empty() && (key[0] == '+' || key[0] == '-')) {
        operation = key[0]; key.erase(0, 1);
    }
    auto dot = key.find('.');
    if (dot == key.npos) throw std::runtime_error("expected setting.property: " + key);
    auto section = key.substr(0, dot);
    if (section == "wifi") section = NM_SETTING_WIRELESS_SETTING_NAME;
    if (section == "wifi-sec") section = NM_SETTING_WIRELESS_SECURITY_SETTING_NAME;
    if (section == "ethernet") section = NM_SETTING_WIRED_SETTING_NAME;
    const auto prop = key.substr(dot + 1);
    auto* setting = nm_connection_get_setting_by_name(c, section.c_str());
    if (!setting) {
        auto type = nm_setting_lookup_type(section.c_str());
        if (!type) throw std::runtime_error("unknown setting: " + section);
        setting = NM_SETTING(g_object_new(type, nullptr));
        nm_connection_add_setting(c, setting);
    }
    if (NM_IS_SETTING_IP_CONFIG(setting) && (prop == "addresses" || prop == "dns" || prop == "dns-search")) {
        auto* ip = NM_SETTING_IP_CONFIG(setting);
        if (operation == '=') {
            if (prop == "addresses") nm_setting_ip_config_clear_addresses(ip);
            if (prop == "dns") nm_setting_ip_config_clear_dns(ip);
            if (prop == "dns-search") nm_setting_ip_config_clear_dns_searches(ip);
        }
        for (const auto& entry : split_list(value)) {
            bool accepted = false;
            if (prop == "dns") accepted = operation == '-' ? nm_setting_ip_config_remove_dns_by_value(ip, entry.c_str())
                : nm_setting_ip_config_add_dns(ip, entry.c_str());
            if (prop == "dns-search") accepted = operation == '-' ? nm_setting_ip_config_remove_dns_search_by_value(ip, entry.c_str())
                : nm_setting_ip_config_add_dns_search(ip, entry.c_str());
            if (prop == "addresses") {
                const auto slash = entry.find('/');
                const auto host = entry.substr(0, slash);
                const bool ipv6 = section == "ipv6";
                const auto prefix = slash == entry.npos ? (ipv6 ? 128u : 32u) : static_cast<unsigned>(std::stoul(entry.substr(slash + 1)));
                GError* error = nullptr;
                std::unique_ptr<NMIPAddress, decltype(&nm_ip_address_unref)> address(
                    nm_ip_address_new(ipv6 ? AF_INET6 : AF_INET, host.c_str(), prefix, &error), nm_ip_address_unref);
                check(error);
                accepted = operation == '-' ? nm_setting_ip_config_remove_address_by_value(ip, address.get())
                    : nm_setting_ip_config_add_address(ip, address.get());
            }
            if (!accepted && operation != '=') throw std::runtime_error("cannot update " + key + ": " + entry);
        }
        return;
    }
    auto* spec = g_object_class_find_property(G_OBJECT_GET_CLASS(setting), prop.c_str());
    if (!spec || !(spec->flags & G_PARAM_WRITABLE)) throw std::runtime_error("unknown or readonly property: " + key);
    GValue v = G_VALUE_INIT;
    g_value_init(&v, G_PARAM_SPEC_VALUE_TYPE(spec));
    struct Cleanup { GValue* value; ~Cleanup() { g_value_unset(value); } } cleanup{&v};
    if (G_VALUE_HOLDS(&v, G_TYPE_STRV)) {
        std::vector<std::string> entries;
        if (operation != '=') {
            GValue old = G_VALUE_INIT;
            g_value_init(&old, G_TYPE_STRV);
            g_object_get_property(G_OBJECT(setting), prop.c_str(), &old);
            for (char** p = static_cast<char**>(g_value_get_boxed(&old)); p && *p; ++p) entries.emplace_back(*p);
            g_value_unset(&old);
        }
        for (auto& entry : split_list(value)) if (operation == '-') std::erase(entries, entry); else entries.push_back(entry);
        std::vector<const char*> ptrs;
        for (auto& entry : entries) ptrs.push_back(entry.c_str());
        ptrs.push_back(nullptr);
        g_value_set_boxed(&v, ptrs.data());
    } else if (operation != '=') throw std::runtime_error("property is not a supported list: " + key);
    else if (value.empty()) g_param_value_set_default(spec, &v);
    else if (G_VALUE_HOLDS_STRING(&v)) g_value_set_string(&v, value.c_str());
    else if (G_VALUE_HOLDS_BOOLEAN(&v)) g_value_set_boolean(&v, boolean(value));
    else if (G_VALUE_HOLDS_INT(&v)) g_value_set_int(&v, std::stoi(value));
    else if (G_VALUE_HOLDS_UINT(&v)) g_value_set_uint(&v, std::stoul(value));
    else if (G_VALUE_HOLDS_INT64(&v)) g_value_set_int64(&v, std::stoll(value));
    else if (G_VALUE_HOLDS_UINT64(&v)) g_value_set_uint64(&v, std::stoull(value));
    else if (G_VALUE_HOLDS_ENUM(&v)) {
        auto* cls = static_cast<GEnumClass*>(g_type_class_ref(G_VALUE_TYPE(&v)));
        auto* val = g_enum_get_value_by_nick(cls, value.c_str());
        if (!val) val = g_enum_get_value_by_name(cls, value.c_str());
        const int numeric = val ? val->value : 0;
        g_type_class_unref(cls);
        g_value_set_enum(&v, val ? numeric : std::stoi(value));
    } else if (G_VALUE_HOLDS_FLAGS(&v)) g_value_set_flags(&v, std::stoul(value, nullptr, 0));
    else if (G_VALUE_HOLDS(&v, G_TYPE_BYTES)) g_value_take_boxed(&v, g_bytes_new(value.data(), value.size()));
    else throw std::runtime_error("unsupported property type: " + key);
    if (g_param_value_validate(spec, &v)) throw std::runtime_error("value outside permitted range: " + key);
    g_object_set_property(G_OBJECT(setting), prop.c_str(), &v);
}

constexpr std::string_view usage = "usage: jes-network <status|listen|devices|wifi|rescan|connect|disconnect|connections|set-autoconnect|forget|up|down|conn|modify|hostname> ...";
} // namespace

int main(int argc, char** argv) {
    if (argc < 2) { std::cerr << usage << '\n'; return 2; }
    const std::string cmd = argv[1];
    if (cmd != "status" && cmd != "listen" && cmd != "devices" && cmd != "wifi" &&
        cmd != "rescan" && cmd != "connect" && cmd != "disconnect" && cmd != "connections" &&
        cmd != "set-autoconnect" && cmd != "forget" && cmd != "up" && cmd != "down" &&
        cmd != "conn" && cmd != "modify" && cmd != "hostname") {
        std::cerr << "jes-network: unknown command: " << cmd << '\n';
        return 2;
    }
    bool action_error = false;
    try {
        auto arg = [&](int n) -> const char* { return argc > n ? argv[n] : ""; };
        auto need = [&](int count, const char* tail) {
            if (argc < count) throw std::runtime_error("usage: jes-network " + cmd + " " + tail);
        };
        if (cmd == "connect" && argc < 3) throw std::runtime_error("ssid required");
        if (cmd == "disconnect") need(3, "<device>");
        if (cmd == "forget" || cmd == "up" || cmd == "down" || cmd == "conn") need(3, "<name>");
        if (cmd == "set-autoconnect") need(4, "<name> <yes|no>");
        if (cmd == "modify" && (argc < 5 || argc % 2 == 0))
            throw std::runtime_error("usage: jes-network modify <name> <key> <value> [key value ...]");
        action_error = cmd == "connect" || cmd == "disconnect" || cmd == "forget" || cmd == "up" ||
                       cmd == "down" || cmd == "modify" || cmd == "set-autoconnect" || cmd == "rescan";
        Network network;
        if (cmd == "status") { emit(network.status()); return 0; }
        if (cmd == "devices") { emit(network.device_rows()); return 0; }
        if (cmd == "wifi") { emit(network.wifi(arg(2))); return 0; }
        if (cmd == "connections") { emit(network.connections()); return 0; }
        if (cmd == "listen") { network.listen(); return 0; }
        if (cmd == "conn") { emit(describe(network.profile(arg(2)))); return 0; }
        if (cmd == "hostname" && argc == 2) {
            char* hostname = nullptr;
            g_object_get(network.client(), NM_CLIENT_HOSTNAME, &hostname, nullptr);
            std::unique_ptr<char, decltype(&g_free)> holder(hostname, g_free);
            std::cout << str(hostname) << std::endl;
            return 0;
        }
        if (cmd == "rescan") network.scan(arg(2));
        if (cmd == "connect") network.connect(arg(2), arg(3), arg(4));
        if (cmd == "disconnect") network.disconnect(network.device(arg(2)));
        if (cmd == "forget") network.forget(network.profile(arg(2)));
        if (cmd == "up") network.activate(NM_CONNECTION(network.profile(arg(2))));
        if (cmd == "down") network.down(network.profile(arg(2)));
        if (cmd == "hostname") network.hostname(arg(2));
        if (cmd == "set-autoconnect") {
            auto* p = network.profile(arg(2));
            modify(NM_CONNECTION(p), "connection.autoconnect", arg(3));
            network.commit(p);
        }
        if (cmd == "modify") {
            auto* p = network.profile(arg(2));
            const auto all_active = network.active();
            const auto was_active = std::any_of(all_active.begin(), all_active.end(), [&](auto* a) { return network.own(a, p); });
            for (int i = 3; i < argc; i += 2) modify(NM_CONNECTION(p), arg(i), arg(i + 1));
            network.commit(p);
            if (was_active) { try { network.activate(NM_CONNECTION(p)); } catch (const std::exception&) {} }
        }
        emit({{"status", "ok"}});
        return 0;
    } catch (const std::exception& e) {
        if (action_error) emit({{"status", "error"}, {"detail", e.what()}});
        else emit({{"error", e.what()}});
        return 1;
    }
}

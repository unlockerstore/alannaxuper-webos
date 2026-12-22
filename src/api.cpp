#include "api.hpp"
#include "log.hpp"
#include "third_party/json.hpp"

#include <curl/curl.h>
#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <unistd.h>
#include <sstream>

using json = nlohmann::json;

namespace ax {

std::string ApiClient::baseUrl_ = "http://127.0.0.1:8920";

static size_t curlWriteStr(void* contents, size_t size, size_t nmemb, void* userp) {
    size_t total = size * nmemb;
    auto* s = static_cast<std::string*>(userp);
    s->append(static_cast<const char*>(contents), total);
    return total;
}

static std::string normalizeAsciiLower(const std::string& in) {
    std::string out;
    out.reserve(in.size());
    for (size_t i = 0; i < in.size(); ++i) {
        unsigned char c = static_cast<unsigned char>(in[i]);
        if (c == 0xC3 && i + 1 < in.size()) {
            unsigned char n = static_cast<unsigned char>(in[i + 1]);
            // UTF-8 Latin-1 accented letters
            if (n == 0xA1 || n == 0x81) { out.push_back('a'); ++i; continue; }
            if (n == 0xA9 || n == 0x89) { out.push_back('e'); ++i; continue; }
            if (n == 0xAD || n == 0x8D) { out.push_back('i'); ++i; continue; }
            if (n == 0xB3 || n == 0x93) { out.push_back('o'); ++i; continue; }
            if (n == 0xBA || n == 0x9A || n == 0xBC || n == 0x9C) { out.push_back('u'); ++i; continue; }
            if (n == 0xB1 || n == 0x91) { out.push_back('n'); ++i; continue; }
        }
        out.push_back(static_cast<char>(std::tolower(c)));
    }
    return out;
}

static int parseYear(const std::string& s) {
    for (size_t i = 0; i + 3 < s.size(); ++i) {
        if ((s[i] == '1' || s[i] == '2') &&
            std::isdigit(static_cast<unsigned char>(s[i + 1])) &&
            std::isdigit(static_cast<unsigned char>(s[i + 2])) &&
            std::isdigit(static_cast<unsigned char>(s[i + 3]))) {
            return std::atoi(s.substr(i, 4).c_str());
        }
    }
    return 0;
}

static double parseDurationSec(const std::string& raw) {
    if (raw.empty()) return 0.0;
    std::string s = normalizeAsciiLower(raw);
    // Format HH:MM:SS or MM:SS
    if (s.find(':') != std::string::npos) {
        int parts[3] = {0, 0, 0};
        int np = 0;
        size_t pos = 0;
        while (pos < s.size() && np < 3) {
            while (pos < s.size() && !std::isdigit(static_cast<unsigned char>(s[pos]))) ++pos;
            if (pos >= s.size()) break;
            int val = 0;
            while (pos < s.size() && std::isdigit(static_cast<unsigned char>(s[pos]))) {
                val = val * 10 + (s[pos] - '0');
                ++pos;
            }
            parts[np++] = val;
        }
        if (np == 3) return parts[0] * 3600.0 + parts[1] * 60.0 + parts[2];
        if (np == 2) return parts[0] * 60.0 + parts[1];
    }
    // Format "1h 38m" or "98 min"
    if (s.find('h') != std::string::npos || s.find('m') != std::string::npos) {
        int h = 0, m = 0;
        size_t hi = s.find('h');
        if (hi != std::string::npos) {
            size_t b = hi;
            while (b > 0 && s[b - 1] == ' ') --b;
            size_t a = b;
            while (a > 0 && std::isdigit(static_cast<unsigned char>(s[a - 1]))) --a;
            if (a < b) h = std::atoi(s.substr(a, b - a).c_str());
        }
        size_t mi = s.find('m');
        if (mi != std::string::npos) {
            size_t b = mi;
            while (b > 0 && s[b - 1] == ' ') --b;
            size_t a = b;
            while (a > 0 && std::isdigit(static_cast<unsigned char>(s[a - 1]))) --a;
            if (a < b) m = std::atoi(s.substr(a, b - a).c_str());
        }
        if (h > 0 || m > 0) return h * 3600.0 + m * 60.0;
    }
    // Plain number
    double v = std::atof(s.c_str());
    if (v <= 0.0) return 0.0;
    if (v > 10000.0) return v / 1000.0;
    if (v >= 20.0 && v <= 400.0) return v * 60.0;
    return v;
}

static std::string jstr(const json& j, const char* key) {
    auto it = j.find(key);
    if (it == j.end() || it->is_null()) return "";
    if (it->is_string()) return it->get<std::string>();
    if (it->is_number_integer()) return std::to_string(it->get<long long>());
    if (it->is_number_float()) {
        char buf[32];
        snprintf(buf, sizeof(buf), "%.1f", it->get<double>());
        return buf;
    }
    return "";
}

static double jnum(const json& j, const char* key) {
    auto it = j.find(key);
    if (it == j.end() || it->is_null()) return 0.0;
    if (it->is_number()) return it->get<double>();
    if (it->is_string()) return std::atof(it->get<std::string>().c_str());
    return 0.0;
}

static int jint(const json& j, const char* key) {
    auto it = j.find(key);
    if (it == j.end() || it->is_null()) return 0;
    if (it->is_number_integer()) return it->get<int>();
    if (it->is_number_float()) return static_cast<int>(it->get<double>());
    if (it->is_string()) return std::atoi(it->get<std::string>().c_str());
    return 0;
}

static bool jbool(const json& j, const char* key) {
    auto it = j.find(key);
    if (it == j.end() || it->is_null()) return false;
    if (it->is_boolean()) return it->get<bool>();
    if (it->is_number_integer()) return it->get<long long>() != 0;
    if (it->is_string()) {
        std::string s = normalizeAsciiLower(it->get<std::string>());
        return s == "true" || s == "1" || s == "yes";
    }
    return false;
}

static std::string extractJsonError(const std::string& body) {
    if (body.empty()) return "";
    try {
        json j = json::parse(body);
        if (!j.is_object()) return "";
        std::string err = jstr(j, "errorText");
        if (err.empty()) err = jstr(j, "error");
        if (err.empty()) err = jstr(j, "message");
        return err;
    } catch (...) {
        return "";
    }
}

static MovieItem parseMovieJson(const json& j) {
    MovieItem m;
    m.id = jstr(j, "id");
    if (m.id.empty()) m.id = jstr(j, "contentId");

    m.title = jstr(j, "title");
    if (m.title.empty()) m.title = jstr(j, "name");

    m.posterUrl = jstr(j, "poster");
    if (m.posterUrl.empty()) m.posterUrl = jstr(j, "posterUrl");
    if (m.posterUrl.empty()) m.posterUrl = jstr(j, "icon");
    if (m.posterUrl.empty()) m.posterUrl = jstr(j, "coverUrl");

    m.backdropUrl = jstr(j, "landscape");
    if (m.backdropUrl.empty()) m.backdropUrl = jstr(j, "backdrop");
    if (m.backdropUrl.empty()) m.backdropUrl = jstr(j, "backdropUrl");
    if (m.backdropUrl.empty()) m.backdropUrl = m.posterUrl;

    std::string rdate = jstr(j, "releaseDate");
    if (rdate.empty()) rdate = jstr(j, "releaseTime");
    if (rdate.empty()) rdate = jstr(j, "year");
    m.yearNum = parseYear(rdate);
    if (m.yearNum > 0) m.year = std::to_string(m.yearNum);
    else m.year = rdate.size() > 4 ? rdate.substr(0, 4) : rdate;

    m.score = jnum(j, "score");
    if (m.score <= 0.0) m.score = jnum(j, "rating");

    m.overview = jstr(j, "synopsis");
    if (m.overview.empty()) m.overview = jstr(j, "description");
    if (m.overview.empty()) m.overview = jstr(j, "overview");

    // Genres can be array or comma string
    auto git = j.find("genres");
    if (git != j.end()) {
        if (git->is_array()) {
            for (const auto& g : *git) {
                if (g.is_string()) {
                    if (!m.genres.empty()) m.genres += ", ";
                    m.genres += g.get<std::string>();
                }
            }
        } else if (git->is_string()) {
            m.genres = git->get<std::string>();
        }
    }
    if (m.genres.empty()) {
        m.genres = jstr(j, "tags");
    }

    std::string durStr = jstr(j, "duration");
    if (durStr.empty()) durStr = jstr(j, "videoLength");
    if (durStr.empty()) durStr = jstr(j, "runtime");
    m.durationSec = parseDurationSec(durStr);

    std::string kind = normalizeAsciiLower(jstr(j, "kind"));
    std::string type = normalizeAsciiLower(jstr(j, "type"));
    m.isSeries = (kind == "serie" || kind == "series" || type == "teleplay");

    return m;
}

ApiClient::ApiClient() {
    curl_global_init(CURL_GLOBAL_DEFAULT);
}

ApiClient::~ApiClient() {
    // Keep curl global alive until process exit
}

std::string ApiClient::urlEncode(const std::string& s) {
    CURL* curl = curl_easy_init();
    if (!curl) return s;
    char* out = curl_easy_escape(curl, s.c_str(), static_cast<int>(s.size()));
    std::string res = out ? out : s;
    if (out) curl_free(out);
    curl_easy_cleanup(curl);
    return res;
}

bool ApiClient::httpGet(const std::string& url, std::string& outBody, long timeoutSec) {
    CURL* curl = curl_easy_init();
    if (!curl) return false;
    outBody.clear();

    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, curlWriteStr);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &outBody);
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 3L);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, timeoutSec);
    curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(curl, CURLOPT_USERAGENT, "AlannaXuper/1.0");

    CURLcode rc = curl_easy_perform(curl);
    long httpCode = 0;
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &httpCode);
    curl_easy_cleanup(curl);

    if (rc != CURLE_OK) {
        bool isPing = url.find("/ping") != std::string::npos;
        if (isPing) {
            AX_WARN("httpGet ping rc=%d (%s)", static_cast<int>(rc), curl_easy_strerror(rc));
        } else {
            AX_ERR("httpGet fail rc=%d (%s) url=%s", static_cast<int>(rc), curl_easy_strerror(rc), url.c_str());
        }
        return false;
    }
    if (httpCode < 200 || httpCode >= 300) {
        if (httpCode >= 500) {
            AX_ERR("httpGet HTTP %ld url=%s", httpCode, url.c_str());
        } else {
            AX_WARN("httpGet HTTP %ld url=%s", httpCode, url.c_str());
        }
        return false;
    }
    return true;
}

bool ApiClient::ping(ApiStatus& outStatus) {
    outStatus.connected = false;
    outStatus.sessionReady = false;
    outStatus.relayAvailable = false;
    outStatus.relayState.clear();
    outStatus.proxyReqs = 0;
    outStatus.proxyErrors = 0;
    outStatus.uptimeSec = 0;
    outStatus.loadErrorsSummary.clear();

    std::string body;
    if (!httpGet(baseUrl_ + "/ping", body, 4)) {
        outStatus.message = "Servicio iniciando...";
        return false;
    }
    try {
        json j = json::parse(body);
        outStatus.connected = j.value("returnValue", false);
        if (j.contains("session") && j["session"].is_object()) {
            outStatus.sessionReady = j["session"].value("ready", false);
        }
        outStatus.relayAvailable = jbool(j, "relayAvailable");
        if (j.contains("relayState") && j["relayState"].is_object()) {
            outStatus.relayState = jstr(j["relayState"], "state");
        } else if (j.contains("relayState") && j["relayState"].is_string()) {
            outStatus.relayState = j["relayState"].get<std::string>();
        }
        if (j.contains("proxyStats") && j["proxyStats"].is_object()) {
            const json& ps = j["proxyStats"];
            outStatus.proxyReqs = jint(ps, "reqs");
            outStatus.proxyErrors = jint(ps, "errors");
        }
        outStatus.uptimeSec = jint(j, "uptime");
        if (j.contains("loadErrors") && j["loadErrors"].is_object()) {
            for (auto it = j["loadErrors"].begin(); it != j["loadErrors"].end(); ++it) {
                bool nonEmpty = false;
                if (it.value().is_string()) {
                    nonEmpty = !it.value().get<std::string>().empty();
                } else if (it.value().is_boolean()) {
                    nonEmpty = it.value().get<bool>();
                } else if (it.value().is_array() || it.value().is_object()) {
                    nonEmpty = !it.value().empty();
                } else if (!it.value().is_null()) {
                    nonEmpty = true;
                }
                if (nonEmpty) {
                    if (!outStatus.loadErrorsSummary.empty()) outStatus.loadErrorsSummary += ", ";
                    outStatus.loadErrorsSummary += it.key();
                }
            }
        }
        outStatus.message = outStatus.sessionReady ? "Conectado" : "Conectando sesión...";
        return outStatus.connected;
    } catch (const std::exception& e) {
        outStatus.connected = false;
        outStatus.message = "Respuesta inválida";
        AX_ERR("ping JSON error: %s", e.what());
        return false;
    } catch (...) {
        outStatus.connected = false;
        outStatus.message = "Respuesta inválida";
        AX_ERR("ping JSON error: unknown");
        return false;
    }
}

bool ApiClient::wakeServiceAndWait(int maxAttempts, ApiStatus& outStatus) {
    if (ping(outStatus)) return true;

    AX_WARN("Service not listening on 8920; waking via luna-send-pub...");
    int rc = system("luna-send-pub -a com.alannaxuper.tv -n 1 luna://com.alannaxuper.tv.service/ping '{}' >/dev/null 2>&1 &");
    (void)rc;

    for (int i = 0; i < maxAttempts; ++i) {
        usleep(600 * 1000);
        if (ping(outStatus)) {
            AX_OK("Service woke up on attempt %d (sessionReady=%d)", i + 1, outStatus.sessionReady ? 1 : 0);
            return true;
        }
        if (i == 3 || i == 18 || i == 33 || i == 48) {
            // Periodic wake attempt without -a for slow cold TV boot
            int rc2 = system("luna-send-pub -n 1 luna://com.alannaxuper.tv.service/ping '{}' >/dev/null 2>&1 &");
            (void)rc2;
        }
    }
    AX_ERR("Service failed to respond after %d attempts", maxAttempts);
    return false;
}

bool ApiClient::fetchCatalog(std::vector<MovieItem>& outItems, int& outTotalPool, bool requestMore) {
    std::string q = requestMore
        ? "{\"category\":\"all\",\"more\":true}"
        : "{\"category\":\"all\"}";
    std::string url = baseUrl_ + "/catalog?q=" + urlEncode(q);
    std::string body;
    if (!httpGet(url, body, 20)) return false;

    try {
        json j = json::parse(body);
        if (!j.value("returnValue", false)) {
            AX_WARN("fetchCatalog returnValue=false");
            return false;
        }
        outTotalPool = j.value("totalPool", 0);
        auto it = j.find("items");
        if (it == j.end() || !it->is_array()) {
            AX_WARN("fetchCatalog missing items array");
            return false;
        }

        std::vector<MovieItem> parsed;
        parsed.reserve(it->size());
        for (const auto& el : *it) {
            if (!el.is_object()) continue;
            MovieItem m = parseMovieJson(el);
            if (!m.id.empty() && !m.title.empty()) {
                parsed.push_back(std::move(m));
            }
        }
        outItems.swap(parsed);
        AX_OK("fetchCatalog OK: %zu items (totalPool=%d)", outItems.size(), outTotalPool);
        return true;
    } catch (const std::exception& e) {
        AX_ERR("fetchCatalog JSON error: %s", e.what());
        return false;
    }
}

bool ApiClient::fetchHomeMovies(std::vector<MovieItem>& outItems) {
    std::string url = baseUrl_ + "/home?q=" + urlEncode("{\"root\":\"movies\"}");
    std::string body;
    if (!httpGet(url, body, 20)) return false;

    try {
        json j = json::parse(body);
        if (!j.value("returnValue", false)) {
            AX_WARN("fetchHomeMovies returnValue=false");
            return false;
        }
        std::vector<MovieItem> parsed;
        auto pushArr = [&](const json& arr) {
            if (!arr.is_array()) return;
            for (const auto& el : arr) {
                if (!el.is_object()) continue;
                MovieItem m = parseMovieJson(el);
                if (!m.id.empty() && !m.title.empty()) {
                    parsed.push_back(std::move(m));
                }
            }
        };
        if (j.contains("items")) pushArr(j["items"]);
        if (j.contains("rows") && j["rows"].is_array()) {
            for (const auto& row : j["rows"]) {
                if (row.is_object() && row.contains("items")) pushArr(row["items"]);
            }
        }
        if (j.contains("featured")) pushArr(j["featured"]);
        outItems.swap(parsed);
        AX_OK("fetchHomeMovies OK: %zu items", outItems.size());
        return true;
    } catch (const std::exception& e) {
        AX_ERR("fetchHomeMovies JSON error: %s", e.what());
        return false;
    }
}

bool ApiClient::searchMovies(const std::string& query, int pageNum, std::vector<MovieItem>& outItems) {
    json q;
    q["value"] = query;
    q["pageNum"] = pageNum;
    std::string url = baseUrl_ + "/search?q=" + urlEncode(q.dump());
    std::string body;
    if (!httpGet(url, body, 15)) return false;

    try {
        json j = json::parse(body);
        if (!j.value("returnValue", false)) {
            AX_WARN("searchMovies '%s' returnValue=false", query.c_str());
            return false;
        }
        auto it = j.find("items");
        if (it == j.end() || !it->is_array()) {
            AX_WARN("searchMovies '%s' missing items array", query.c_str());
            return false;
        }
        std::vector<MovieItem> parsed;
        parsed.reserve(it->size());
        for (const auto& el : *it) {
            if (!el.is_object()) continue;
            MovieItem m = parseMovieJson(el);
            if (!m.id.empty() && !m.title.empty()) {
                parsed.push_back(std::move(m));
            }
        }
        outItems.swap(parsed);
        AX_OK("searchMovies '%s' OK: %zu items", query.c_str(), outItems.size());
        return true;
    } catch (const std::exception& e) {
        AX_ERR("searchMovies '%s' JSON error: %s", query.c_str(), e.what());
        return false;
    } catch (...) {
        AX_ERR("searchMovies '%s' JSON error: unknown", query.c_str());
        return false;
    }
}

bool ApiClient::fetchDetail(const std::string& contentId, MovieItem& inOutItem) {
    json q;
    q["contentId"] = contentId;
    std::string url = baseUrl_ + "/detail?q=" + urlEncode(q.dump());
    std::string body;
    if (!httpGet(url, body, 12)) return false;

    try {
        json j = json::parse(body);
        if (!j.value("returnValue", false)) return false;
        const json& src = (j.contains("item") && j["item"].is_object()) ? j["item"] : j;
        MovieItem d = parseMovieJson(src);
        if (!d.overview.empty()) inOutItem.overview = d.overview;
        if (!d.genres.empty()) inOutItem.genres = d.genres;
        if (!d.year.empty()) { inOutItem.year = d.year; inOutItem.yearNum = d.yearNum; }
        if (d.score > 0.0) inOutItem.score = d.score;
        if (d.durationSec > 1.0) inOutItem.durationSec = d.durationSec;
        if (!d.backdropUrl.empty()) inOutItem.backdropUrl = d.backdropUrl;
        if (!d.posterUrl.empty() && inOutItem.posterUrl.empty()) inOutItem.posterUrl = d.posterUrl;
        return true;
    } catch (...) {
        return false;
    }
}

bool ApiClient::fetchLiveCategories(std::vector<LiveCategory>& outCats) {
    std::string url = baseUrl_ + "/liveCategories";
    std::string body;
    if (!httpGet(url, body, 15)) {
        AX_ERR("fetchLiveCategories HTTP failed");
        return false;
    }

    try {
        json j = json::parse(body);
        if (!j.value("returnValue", false)) {
            std::string err = jstr(j, "errorText");
            AX_ERR("fetchLiveCategories fail: %s", err.empty() ? "returnValue=false" : err.c_str());
            return false;
        }
        auto it = j.find("categories");
        if (it == j.end() || !it->is_array()) {
            AX_ERR("fetchLiveCategories missing categories array");
            return false;
        }

        std::vector<LiveCategory> parsed;
        parsed.reserve(it->size());
        for (const auto& el : *it) {
            if (!el.is_object()) continue;
            LiveCategory c;
            c.id = jint(el, "id");
            c.name = jstr(el, "name");
            c.code = jstr(el, "code");
            if (c.id != 0 || !c.name.empty() || !c.code.empty()) {
                parsed.push_back(std::move(c));
            }
        }
        outCats.swap(parsed);
        AX_OK("fetchLiveCategories OK: %zu categories", outCats.size());
        return true;
    } catch (const std::exception& e) {
        AX_ERR("fetchLiveCategories JSON error: %s", e.what());
        return false;
    }
}

bool ApiClient::fetchLiveChannels(int columnId, int pageNum, int pageSize, std::vector<LiveChannel>& outChannels, bool& outHasMore) {
    outHasMore = false;
    json q;
    q["columnId"] = columnId;
    q["pageNum"] = pageNum;
    q["pageSize"] = pageSize;
    std::string url = baseUrl_ + "/liveChannels?q=" + urlEncode(q.dump());
    std::string body;
    if (!httpGet(url, body, 15)) {
        AX_ERR("fetchLiveChannels col=%d p=%d HTTP failed", columnId, pageNum);
        return false;
    }

    try {
        json j = json::parse(body);
        if (!j.value("returnValue", false)) {
            std::string err = jstr(j, "errorText");
            AX_ERR("fetchLiveChannels col=%d p=%d fail: %s", columnId, pageNum, err.empty() ? "returnValue=false" : err.c_str());
            return false;
        }
        auto it = j.find("channels");
        if (it == j.end() || !it->is_array()) {
            AX_ERR("fetchLiveChannels col=%d p=%d missing channels array", columnId, pageNum);
            return false;
        }

        std::vector<LiveChannel> parsed;
        parsed.reserve(it->size());
        for (const auto& el : *it) {
            if (!el.is_object()) continue;
            LiveChannel ch;
            ch.channelCode = jstr(el, "channelCode");
            ch.index = jint(el, "index");
            ch.name = jstr(el, "name");
            ch.logo = jstr(el, "logo");
            ch.uhd = jbool(el, "uhd");
            ch.now = jstr(el, "now");
            if (!ch.channelCode.empty() || !ch.name.empty()) {
                parsed.push_back(std::move(ch));
            }
        }
        outHasMore = jbool(j, "hasMore");
        outChannels.swap(parsed);
        AX_OK("fetchLiveChannels col=%d p=%d OK: %zu channels (hasMore=%d)", columnId, pageNum, outChannels.size(), outHasMore ? 1 : 0);
        return true;
    } catch (const std::exception& e) {
        AX_ERR("fetchLiveChannels col=%d p=%d JSON error: %s", columnId, pageNum, e.what());
        return false;
    }
}

bool ApiClient::resolveLive(const std::string& channelCode, const std::string& name, bool force, StreamInfo& outStream) {
    outStream = StreamInfo{};
    json q;
    q["channelCode"] = channelCode;
    q["name"] = name;
    q["force"] = force;
    std::string url = baseUrl_ + "/resolveLive?q=" + urlEncode(q.dump());
    std::string body;
    if (!httpGet(url, body, 22)) {
        outStream.errorText = extractJsonError(body);
        if (outStream.errorText.empty()) outStream.errorText = "Error de conexión al resolver canal";
        AX_ERR("resolveLive '%s' HTTP failed: %s", name.c_str(), outStream.errorText.c_str());
        return false;
    }

    try {
        json j = json::parse(body);
        outStream.proxyPath = jstr(j, "proxyPath");
        outStream.directUrl = jstr(j, "url");
        outStream.mime = jstr(j, "mime");
        outStream.isHls = jbool(j, "isHls");
        outStream.errorText = jstr(j, "errorText");

        if (!j.value("returnValue", false) || (outStream.proxyPath.empty() && outStream.directUrl.empty())) {
            if (outStream.errorText.empty()) outStream.errorText = "No se pudo obtener el stream en vivo";
            AX_ERR("resolveLive '%s' fail: %s", name.c_str(), outStream.errorText.c_str());
            return false;
        }
        AX_OK("resolveLive '%s' OK: hls=%d mime=%s path=%s",
              name.c_str(), outStream.isHls ? 1 : 0, outStream.mime.c_str(), outStream.proxyPath.c_str());
        return true;
    } catch (const std::exception& e) {
        outStream.errorText = "Respuesta JSON inválida";
        AX_ERR("resolveLive '%s' JSON error: %s", name.c_str(), e.what());
        return false;
    }
}

bool ApiClient::resolveVod(const std::string& contentId, const std::string& title, bool smoothMode, const std::string& quality, StreamInfo& outStream) {
    outStream = StreamInfo{};
    json q;
    q["contentId"] = contentId;
    q["title"] = title;
    q["quality"] = quality;
    bool wantUhd = (quality == "2160");
    q["hevc"] = wantUhd;
    q["uhd"] = wantUhd;
    q["audioPreference"] = "es-lat";
    if (smoothMode) {
        q["forceRelay"] = true;
    }
    const char* endpoint = smoothMode ? "/resolveSmooth" : "/resolve";
    std::string url = baseUrl_ + endpoint + "?q=" + urlEncode(q.dump());
    std::string body;
    if (!httpGet(url, body, 25)) {
        outStream.errorText = extractJsonError(body);
        if (outStream.errorText.empty()) outStream.errorText = "Error de conexión al resolver video";
        AX_ERR("resolveVod '%s' (%s/%s) HTTP failed: %s",
               title.c_str(), smoothMode ? "smooth" : "direct", quality.c_str(), outStream.errorText.c_str());
        return false;
    }

    try {
        json j = json::parse(body);
        outStream.proxyPath = jstr(j, "proxyPath");
        outStream.directUrl = jstr(j, "url");
        outStream.mime = jstr(j, "mime");
        outStream.isHls = jbool(j, "isHls");
        outStream.isRelay = jbool(j, "isRelay");
        double rawDur = jnum(j, "duration");
        if (rawDur <= 0.0) rawDur = parseDurationSec(jstr(j, "duration"));
        else if (rawDur > 10000.0) rawDur /= 1000.0;
        else if (rawDur >= 20.0 && rawDur <= 400.0) rawDur *= 60.0;
        outStream.durationSec = rawDur > 0.0 ? rawDur : 0.0;
        outStream.audioTracks = jstr(j, "audio");
        outStream.errorText = jstr(j, "errorText");

        if (!j.value("returnValue", false) || (outStream.proxyPath.empty() && outStream.directUrl.empty())) {
            if (outStream.errorText.empty()) outStream.errorText = "No se pudo obtener el stream";
            AX_ERR("resolveVod '%s' (%s/%s) fail: %s",
                   title.c_str(), smoothMode ? "smooth" : "direct", quality.c_str(), outStream.errorText.c_str());
            return false;
        }
        AX_OK("resolveVod '%s' (%s/%s) OK: hls=%d relay=%d mime=%s path=%s",
              title.c_str(), smoothMode ? "smooth" : "direct", quality.c_str(),
              outStream.isHls ? 1 : 0, outStream.isRelay ? 1 : 0,
              outStream.mime.c_str(), outStream.proxyPath.c_str());
        return true;
    } catch (const std::exception& e) {
        outStream.errorText = "Respuesta JSON inválida";
        AX_ERR("resolveVod '%s' (%s/%s) JSON error: %s",
               title.c_str(), smoothMode ? "smooth" : "direct", quality.c_str(), e.what());
        return false;
    }
}

void ApiClient::abortMedia() {
    std::string body;
    if (httpGet(baseUrl_ + "/abortMedia", body, 3)) {
        AX_LOG("abortMedia OK");
    } else {
        AX_WARN("abortMedia failed");
    }
}

bool ApiClient::fetchRelayStatus(RelayStatus& outStatus) {
    outStatus = RelayStatus{};
    std::string body;
    if (!httpGet("http://127.0.0.1:8921/status", body, 2) || body.empty()) {
        return false;
    }
    try {
        json j = json::parse(body);
        outStatus.phase = jstr(j, "phase");
        outStatus.plan = jstr(j, "plan");
        outStatus.detail = jstr(j, "detail");
        outStatus.running = j.value("running", false);
        outStatus.elapsedMs = j.value("elapsedMs", 0);
        return true;
    } catch (...) {
        return false;
    }
}

bool ApiClient::detectCountry(std::string& outCountryName, std::string& outCountryCode) {
    outCountryName = "Colombia";
    outCountryCode = "CO";
    std::string body;
    if (!httpGet("http://ip-api.com/json/?fields=status,country,countryCode&lang=es", body, 4) || body.empty()) {
        AX_WARN("Geo-IP lookup unavailable; defaulting to Colombia (CO)");
        return false;
    }
    try {
        json j = json::parse(body);
        std::string status = jstr(j, "status");
        std::string country = jstr(j, "country");
        std::string code = jstr(j, "countryCode");
        if (status == "success" && !country.empty()) {
            outCountryName = country;
            outCountryCode = code;
            AX_OK("Geo-IP detected country: %s (%s)", outCountryName.c_str(), outCountryCode.c_str());
            return true;
        }
    } catch (...) {
    }
    AX_WARN("Geo-IP response invalid; defaulting to Colombia (CO)");
    return false;
}

bool ApiClient::checkUpdate(UpdateInfo& outInfo) {
    outInfo = UpdateInfo{};
    std::string body;
    if (!httpGet(baseUrl_ + "/checkUpdate", body, 15) || body.empty()) {
        outInfo.errorText = "No se pudo conectar con GitHub";
        return false;
    }
    try {
        json j = json::parse(body);
        if (!j.value("returnValue", false)) {
            outInfo.errorText = jstr(j, "errorText");
            if (outInfo.errorText.empty()) outInfo.errorText = "Error consultando actualización";
            return false;
        }
        outInfo.updateAvailable = j.value("updateAvailable", false);
        outInfo.currentVersion = jstr(j, "currentVersion");
        outInfo.latestVersion = jstr(j, "latestVersion");
        outInfo.ipkUrl = jstr(j, "ipkUrl");
        outInfo.changelog = jstr(j, "changelog");
        outInfo.releaseDate = jstr(j, "releaseDate");
        AX_OK("checkUpdate OK: current=%s latest=%s avail=%d",
              outInfo.currentVersion.c_str(), outInfo.latestVersion.c_str(),
              outInfo.updateAvailable ? 1 : 0);
        return true;
    } catch (const std::exception& e) {
        outInfo.errorText = "Respuesta JSON inválida";
        AX_ERR("checkUpdate JSON error: %s", e.what());
        return false;
    }
}

bool ApiClient::startApplyUpdate(const std::string& ipkUrl, const std::string& targetVersion) {
    if (ipkUrl.empty()) return false;
    json q;
    q["ipkUrl"] = ipkUrl;
    q["targetVersion"] = targetVersion;
    std::string url = baseUrl_ + "/applyUpdate?q=" + urlEncode(q.dump());
    std::string body;
    bool ok = httpGet(url, body, 10);
    AX_LOG("startApplyUpdate (%s) -> ok=%d", targetVersion.c_str(), ok ? 1 : 0);
    return ok;
}

bool ApiClient::fetchUpdateProgress(UpdateProgress& outProgress) {
    outProgress = UpdateProgress{};
    std::string body;
    if (!httpGet(baseUrl_ + "/updateStatus", body, 3) || body.empty()) {
        return false;
    }
    try {
        json j = json::parse(body);
        outProgress.state = jstr(j, "state");
        outProgress.percent = j.value("percent", 0);
        outProgress.message = jstr(j, "message");
        outProgress.error = jstr(j, "error");
        return true;
    } catch (...) {
        return false;
    }
}

std::vector<CategoryDef> ApiClient::defaultCategories() {
    return {
        { "scifi",    "Ciencia ficción",      false, false, false },
        { "live",     "TV en vivo",           false, true,  false },
        { "history",  "Historial",            false, false, true  },
        { "new2026",  "Estrenos 2026",        false, false, false },
        { "all",      "Todas las películas",  false, false, false },
        { "action",   "Acción",               false, false, false },
        { "comedy",   "Comedia",              false, false, false },
        { "horror",   "Terror",               false, false, false },
        { "drama",    "Drama",                false, false, false },
        { "animation","Animación",            false, false, false },
        { "search",   "Buscar",               true,  false, false }
    };
}

static bool hasAnyKeyword(const std::string& hay, std::initializer_list<const char*> kws) {
    for (const char* kw : kws) {
        if (hay.find(kw) != std::string::npos) return true;
    }
    return false;
}

std::vector<MovieItem> ApiClient::filterAndSort(
    const std::vector<MovieItem>& pool,
    const std::string& categoryId,
    SortMode sortMode) {

    std::vector<MovieItem> out;
    out.reserve(pool.size());

    for (const auto& m : pool) {
        if (categoryId == "all") {
            out.push_back(m);
            continue;
        }
        if (categoryId == "new2026") {
            if (m.yearNum >= 2025) out.push_back(m);
            continue;
        }
        std::string g = normalizeAsciiLower(m.genres + " " + m.title);
        std::string gt = normalizeAsciiLower(m.genres);
        if (categoryId == "scifi") {
            if (hasAnyKeyword(gt, {"ciencia", "ficci", "sci-fi", "scifi", "science fiction", "fantas", "futur", "espacio"}) ||
                hasAnyKeyword(g, {"sci-fi", "scifi"})) {
                out.push_back(m);
            }
        } else if (categoryId == "action") {
            if (hasAnyKeyword(gt, {"accion", "action", "aventura", "adventure", "belic", "war"})) out.push_back(m);
        } else if (categoryId == "comedy") {
            if (hasAnyKeyword(gt, {"comedia", "comedy", "humor"})) out.push_back(m);
        } else if (categoryId == "horror") {
            if (hasAnyKeyword(gt, {"terror", "horror", "miedo", "suspenso", "thriller"})) out.push_back(m);
        } else if (categoryId == "drama") {
            if (hasAnyKeyword(gt, {"drama", "romance", "historia", "biograf"})) out.push_back(m);
        } else if (categoryId == "animation") {
            if (hasAnyKeyword(gt, {"animac", "animation", "anime", "infantil", "family", "familia"})) out.push_back(m);
        } else {
            out.push_back(m);
        }
    }

    // Effective sort: Estrenos defaults to YearDesc
    SortMode eff = sortMode;
    if (eff == SortMode::Default && categoryId == "new2026") {
        eff = SortMode::YearDesc;
    }

    if (eff == SortMode::YearDesc) {
        std::stable_sort(out.begin(), out.end(), [](const MovieItem& a, const MovieItem& b) {
            if (a.yearNum != b.yearNum) return a.yearNum > b.yearNum;
            return a.score > b.score;
        });
    } else if (eff == SortMode::YearAsc) {
        std::stable_sort(out.begin(), out.end(), [](const MovieItem& a, const MovieItem& b) {
            int ya = a.yearNum > 0 ? a.yearNum : 9999;
            int yb = b.yearNum > 0 ? b.yearNum : 9999;
            return ya < yb;
        });
    } else if (eff == SortMode::TitleAsc) {
        std::stable_sort(out.begin(), out.end(), [](const MovieItem& a, const MovieItem& b) {
            return normalizeAsciiLower(a.title) < normalizeAsciiLower(b.title);
        });
    } else if (eff == SortMode::TitleDesc) {
        std::stable_sort(out.begin(), out.end(), [](const MovieItem& a, const MovieItem& b) {
            return normalizeAsciiLower(a.title) > normalizeAsciiLower(b.title);
        });
    } else if (eff == SortMode::ScoreDesc) {
        std::stable_sort(out.begin(), out.end(), [](const MovieItem& a, const MovieItem& b) {
            return a.score > b.score;
        });
    }

    return out;
}

} // namespace ax

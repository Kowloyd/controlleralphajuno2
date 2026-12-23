#include "PresetLibrary.h"
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <fstream>
#include <set>
#include <sstream>

namespace aj
{

namespace
{
    std::string lower (std::string s)
    {
        for (auto& c : s) c = (char) std::tolower ((unsigned char) c);
        return s;
    }
}

PresetLibrary::PresetLibrary()
    : factory ((size_t) kFactorySlots), user ((size_t) kUserSlots)
{
}

void PresetLibrary::loadFactoryPresets (const std::vector<Preset>& presets)
{
    for (auto& f : factory) f.reset();
    for (size_t i = 0; i < presets.size() && i < factory.size(); ++i)
    {
        factory[i] = presets[i];
        factory[i]->factory = true;
    }
    changed();
}

Preset* PresetLibrary::get (Bank bank, int slot)
{
    if (slot < 0) return nullptr;
    switch (bank)
    {
        case Bank::Factory: return slot < (int) factory.size() && factory[(size_t) slot] ? &*factory[(size_t) slot] : nullptr;
        case Bank::User:    return slot < (int) user.size() && user[(size_t) slot] ? &*user[(size_t) slot] : nullptr;
        case Bank::Files:   return slot < (int) files.size() ? &files[(size_t) slot] : nullptr;
    }
    return nullptr;
}

const Preset* PresetLibrary::get (Bank bank, int slot) const
{
    return const_cast<PresetLibrary*> (this)->get (bank, slot);
}

int PresetLibrary::saveToUser (Preset p, int slot)
{
    if (slot < 0)
    {
        auto it = std::find_if (user.begin(), user.end(), [] (auto& o) { return ! o.has_value(); });
        if (it == user.end()) return -1;
        slot = (int) std::distance (user.begin(), it);
    }
    if (slot >= (int) user.size()) return -1;
    if (p.id.empty()) p.id = Preset::newId();
    if (p.created.empty()) p.created = Preset::nowIso();
    p.modified = Preset::nowIso();
    p.factory = false;
    p.patch.name = sanitiseToneName (p.patch.name);
    user[(size_t) slot] = std::move (p);
    changed();
    return slot;
}

bool PresetLibrary::rename (Bank bank, int slot, const std::string& newName)
{
    if (bank == Bank::Factory) return false;
    if (auto* p = get (bank, slot))
    {
        p->patch.name = sanitiseToneName (newName);
        p->modified = Preset::nowIso();
        changed();
        return true;
    }
    return false;
}

int PresetLibrary::duplicate (Bank bank, int slot)
{
    if (auto* p = get (bank, slot))
    {
        Preset copy = *p;
        copy.id = Preset::newId();
        copy.created = Preset::nowIso();
        copy.favorite = false;
        return saveToUser (copy);
    }
    return -1;
}

bool PresetLibrary::remove (Bank bank, int slot)
{
    if (bank == Bank::Factory) return false;
    if (bank == Bank::User && get (bank, slot)) { user[(size_t) slot].reset(); changed(); return true; }
    if (bank == Bank::Files && get (bank, slot)) { files.erase (files.begin() + slot); changed(); return true; }
    return false;
}

bool PresetLibrary::setFavorite (Bank bank, int slot, bool fav)
{
    if (auto* p = get (bank, slot)) { p->favorite = fav; changed(); return true; }
    return false;
}

bool PresetLibrary::setCategory (Bank bank, int slot, const std::string& category)
{
    if (bank == Bank::Factory) return false;
    if (auto* p = get (bank, slot)) { p->category = category; p->modified = Preset::nowIso(); changed(); return true; }
    return false;
}

bool PresetLibrary::setTags (Bank bank, int slot, const std::vector<std::string>& tags)
{
    if (bank == Bank::Factory) return false;
    if (auto* p = get (bank, slot)) { p->tags = tags; p->modified = Preset::nowIso(); changed(); return true; }
    return false;
}

void PresetLibrary::markUsed (Bank bank, int slot, int64_t nowSeconds)
{
    if (auto* p = get (bank, slot)) p->lastUsed = nowSeconds;
}

std::vector<PresetLibrary::Entry> PresetLibrary::search (const Query& q) const
{
    std::vector<Entry> out;
    const auto needle = lower (q.text);
    auto consider = [&] (Bank b, int slot, const Preset& p)
    {
        if (q.bank && *q.bank != b) return;
        if (q.favoritesOnly && ! p.favorite) return;
        if (! q.category.empty() && p.category != q.category) return;
        if (! q.tag.empty() && std::find (p.tags.begin(), p.tags.end(), q.tag) == p.tags.end()) return;
        if (! needle.empty())
        {
            std::string hay = lower (p.patch.name + " " + p.notes + " " + p.category);
            for (auto& t : p.tags) hay += " " + lower (t);
            if (hay.find (needle) == std::string::npos) return;
        }
        out.push_back ({ b, slot, &p });
    };

    for (size_t i = 0; i < factory.size(); ++i) if (factory[i]) consider (Bank::Factory, (int) i, *factory[i]);
    for (size_t i = 0; i < user.size(); ++i)    if (user[i])    consider (Bank::User, (int) i, *user[i]);
    for (size_t i = 0; i < files.size(); ++i)   consider (Bank::Files, (int) i, files[i]);

    auto key = [&] (const Entry& e) -> std::string
    {
        switch (q.sort)
        {
            case SortBy::Name:     return lower (e.preset->patch.name);
            case SortBy::Category: return lower (e.preset->category) + "|" + lower (e.preset->patch.name);
            case SortBy::Created:  return e.preset->created;
            case SortBy::LastUsed: { char b[24]; std::snprintf (b, sizeof (b), "%020lld", (long long) e.preset->lastUsed); return b; }
        }
        return {};
    };
    std::stable_sort (out.begin(), out.end(), [&] (const Entry& a, const Entry& b)
    {
        return q.descending ? key (b) < key (a) : key (a) < key (b);
    });
    return out;
}

std::vector<PresetLibrary::Entry> PresetLibrary::recentlyUsed (size_t max) const
{
    Query q;
    q.sort = SortBy::LastUsed;
    q.descending = true;
    auto all = search (q);
    all.erase (std::remove_if (all.begin(), all.end(), [] (const Entry& e) { return e.preset->lastUsed == 0; }), all.end());
    if (all.size() > max) all.resize (max);
    return all;
}

std::vector<std::string> PresetLibrary::allCategories() const
{
    auto c = defaultCategories();
    for (auto& x : customCategories)
        if (std::find (c.begin(), c.end(), x) == c.end()) c.push_back (x);
    return c;
}

std::vector<std::string> PresetLibrary::allTags() const
{
    std::set<std::string> s;
    auto add = [&] (const Preset& p) { for (auto& t : p.tags) s.insert (t); };
    for (auto& f : factory) if (f) add (*f);
    for (auto& u : user) if (u) add (*u);
    for (auto& f : files) add (f);
    return { s.begin(), s.end() };
}

void PresetLibrary::addCustomCategory (const std::string& c)
{
    if (! c.empty() && std::find (customCategories.begin(), customCategories.end(), c) == customCategories.end())
    {
        customCategories.push_back (c);
        changed();
    }
}

// --------------------------------------------------------------------------------------
bool PresetLibrary::writeBytes (const std::filesystem::path& file, const Bytes& b)
{
    std::error_code ec;
    if (file.has_parent_path()) std::filesystem::create_directories (file.parent_path(), ec);
    std::ofstream os (file, std::ios::binary | std::ios::trunc);
    if (! os) return false;
    os.write ((const char*) b.data(), (std::streamsize) b.size());
    return (bool) os;
}

std::optional<Bytes> PresetLibrary::readBytes (const std::filesystem::path& file)
{
    std::ifstream is (file, std::ios::binary);
    if (! is) return std::nullopt;
    return Bytes ((std::istreambuf_iterator<char> (is)), std::istreambuf_iterator<char>());
}

static bool writeText (const std::filesystem::path& file, const std::string& s, std::string* error)
{
    if (! PresetLibrary::writeBytes (file, Bytes (s.begin(), s.end())))
    {
        if (error) *error = "Cannot write " + file.string();
        return false;
    }
    return true;
}

bool PresetLibrary::saveUserLibrary (const std::filesystem::path& file, std::string* error) const
{
    auto root = json::Value::object();
    root["format"] = "AlphaJunoEditor.userLibrary";
    root["version"] = 1;
    auto arr = json::Value::array();
    for (size_t i = 0; i < user.size(); ++i)
        if (user[i])
        {
            auto v = user[i]->toJson();
            v["slot"] = (int) i;
            arr.push (v);
        }
    root["presets"] = arr;
    auto cats = json::Value::array();
    for (auto& c : customCategories) cats.push (c);
    root["customCategories"] = cats;

    // favourites / last-used for factory presets are user state, stored here as well
    auto fstate = json::Value::object();
    for (auto& f : factory)
        if (f && (f->favorite || f->lastUsed))
        {
            auto s = json::Value::object();
            s["favorite"] = f->favorite;
            s["lastUsed"] = (double) f->lastUsed;
            fstate[f->id] = s;
        }
    root["factoryState"] = fstate;
    return writeText (file, root.dump(), error);
}

bool PresetLibrary::loadUserLibrary (const std::filesystem::path& file, std::string* error)
{
    auto bytes = readBytes (file);
    if (! bytes) { if (error) *error = "Cannot read " + file.string(); return false; }
    std::string perr;
    auto root = json::Value::parse (std::string (bytes->begin(), bytes->end()), &perr);
    if (! root.isObject() || root.get ("format").asString() != "AlphaJunoEditor.userLibrary")
    {
        if (error) *error = perr.empty() ? "Not a user library file" : perr;
        return false;
    }
    for (auto& u : user) u.reset();
    const auto& arr = root.get ("presets");
    for (size_t i = 0; i < arr.size(); ++i)
    {
        const int slot = arr[i].get ("slot").asInt (-1);
        if (slot >= 0 && slot < (int) user.size())
            user[(size_t) slot] = Preset::fromJson (arr[i]);
    }
    customCategories.clear();
    const auto& cats = root.get ("customCategories");
    for (size_t i = 0; i < cats.size(); ++i) customCategories.push_back (cats[i].asString());
    const auto& fstate = root.get ("factoryState");
    for (auto& f : factory)
        if (f && fstate.has (f->id))
        {
            f->favorite = fstate.get (f->id).get ("favorite").asBool();
            f->lastUsed = (int64_t) fstate.get (f->id).get ("lastUsed").asNumber();
        }
    changed();
    return true;
}

bool PresetLibrary::exportPresetFile (const Preset& p, const std::filesystem::path& file, std::string* error)
{
    return writeText (file, p.toJson().dump(), error);
}

std::optional<Preset> PresetLibrary::importPresetFile (const std::filesystem::path& file, std::string* error)
{
    auto bytes = readBytes (file);
    if (! bytes) { if (error) *error = "Cannot read " + file.string(); return std::nullopt; }
    std::string perr;
    auto v = json::Value::parse (std::string (bytes->begin(), bytes->end()), &perr);
    if (! v.isObject() || v.get ("format").asString() != "AlphaJunoEditor.preset")
    {
        if (error) *error = perr.empty() ? "Not an Alpha Juno Editor preset" : perr;
        return std::nullopt;
    }
    auto p = Preset::fromJson (v);
    p.factory = false;
    return p;
}

int PresetLibrary::scanPresetFolder (const std::filesystem::path& folder)
{
    files.clear();
    std::error_code ec;
    if (! std::filesystem::is_directory (folder, ec)) { changed(); return 0; }
    for (auto& e : std::filesystem::recursive_directory_iterator (folder, ec))
        if (e.is_regular_file() && e.path().extension() == ".ajpreset")
            if (auto p = importPresetFile (e.path()))
                files.push_back (*p);
    changed();
    return (int) files.size();
}

int PresetLibrary::importSyxToUser (const Bytes& data, std::string* report)
{
    auto tones = syx::importTones (data, report);
    int n = 0;
    for (auto& t : tones)
    {
        t.category = "Other";
        t.tags.push_back ("Imported");
        if (saveToUser (t) < 0) break;
        ++n;
    }
    if (report && n < (int) tones.size())
        *report += "; user bank full after " + std::to_string (n) + " tones";
    return n;
}

} // namespace aj

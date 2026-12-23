// Preset librarian: factory bank (500 slots), user bank (1000 slots) and unlimited
// additional .ajpreset files. These are software capacities — the Alpha Juno 2 itself
// stores 64 memory tones (+64 on an M-64C cartridge) and 64 presets.
#pragma once

#include "Preset.h"
#include <filesystem>
#include <functional>
#include <optional>

namespace aj
{

class PresetLibrary
{
public:
    static constexpr int kFactorySlots = 500;
    static constexpr int kUserSlots    = 1000;

    enum class Bank { Factory, User, Files };
    enum class SortBy { Name, Category, Created, LastUsed };

    struct Query
    {
        std::string text;                 // matches name, tags, notes (case-insensitive)
        std::string category;             // empty = all
        std::string tag;                  // empty = all
        bool favoritesOnly = false;
        std::optional<Bank> bank;
        SortBy sort = SortBy::Name;
        bool descending = false;
    };

    struct Entry { Bank bank; int slot; const Preset* preset; };

    PresetLibrary();

    // banks --------------------------------------------------------------------------
    const std::vector<std::optional<Preset>>& factoryBank() const { return factory; }
    const std::vector<std::optional<Preset>>& userBank() const    { return user; }
    const std::vector<Preset>& fileBank() const                   { return files; }

    void loadFactoryPresets (const std::vector<Preset>& presets);

    // editing ------------------------------------------------------------------------
    /** Store in the given user slot (or the first free one if slot < 0). Returns slot or -1 if full. */
    int  saveToUser (Preset p, int slot = -1);
    bool rename (Bank bank, int slot, const std::string& newName);
    int  duplicate (Bank bank, int slot);                   // into the first free user slot
    bool remove (Bank bank, int slot);                      // factory presets cannot be removed
    bool setFavorite (Bank bank, int slot, bool fav);
    bool setCategory (Bank bank, int slot, const std::string& category);
    bool setTags (Bank bank, int slot, const std::vector<std::string>& tags);
    void markUsed (Bank bank, int slot, int64_t nowSeconds);
    Preset* get (Bank bank, int slot);
    const Preset* get (Bank bank, int slot) const;

    // query --------------------------------------------------------------------------
    std::vector<Entry> search (const Query& q) const;
    std::vector<Entry> recentlyUsed (size_t max = 20) const;
    std::vector<std::string> allCategories() const;          // defaults + custom
    std::vector<std::string> allTags() const;
    void addCustomCategory (const std::string& c);

    // persistence --------------------------------------------------------------------
    bool saveUserLibrary (const std::filesystem::path& file, std::string* error = nullptr) const;
    bool loadUserLibrary (const std::filesystem::path& file, std::string* error = nullptr);
    /** Scan a folder for additional .ajpreset files (unlimited). */
    int  scanPresetFolder (const std::filesystem::path& folder);

    static bool exportPresetFile (const Preset& p, const std::filesystem::path& file, std::string* error = nullptr);
    static std::optional<Preset> importPresetFile (const std::filesystem::path& file, std::string* error = nullptr);
    static bool writeBytes (const std::filesystem::path& file, const Bytes& b);
    static std::optional<Bytes> readBytes (const std::filesystem::path& file);

    /** Import a .syx file: every tone is stored in free user slots. Returns number imported. */
    int importSyxToUser (const Bytes& data, std::string* report = nullptr);

    std::function<void()> onChange;

private:
    void changed() { if (onChange) onChange(); }

    std::vector<std::optional<Preset>> factory, user;
    std::vector<Preset> files;
    std::vector<std::string> customCategories;
};

std::vector<Preset> makeFactoryPresets();

} // namespace aj

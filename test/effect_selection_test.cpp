#include "effect_selection.hpp"

#include <cstdio>
#include <vector>

using namespace vkBasalt;

static int failures = 0;

static void expect(bool condition, const char* what)
{
    if (condition)
        return;
    std::printf("FAIL: %s\n", what);
    failures++;
}

int main()
{
    const std::vector<std::string> selected{
        "Framework", "ZenRT", "Framework", "Disabled", "ZenRT", "Unknown"};
    std::map<std::string, bool> states{
        {"Framework", true}, {"ZenRT", true}, {"Disabled", false}};

    expect(enabledEffectNames(selected, states)
               == std::vector<std::string>({"Framework", "ZenRT", "Framework", "ZenRT"}),
           "only enabled entries are built, repeated instances kept in their order");

    expect(enabledEffectNames(selected, {{"Framework", false}, {"ZenRT", false}, {"Disabled", false}}).empty(),
           "no enabled entry is a bypass-only chain, not a return of the whole selected list");

    states["Disabled"] = true;
    expect(enabledEffectNames(selected, states)
               == std::vector<std::string>({"Framework", "ZenRT", "Framework", "Disabled", "ZenRT"}),
           "an entry enabled again comes back in its selected place");
    expect(selected == std::vector<std::string>({"Framework", "ZenRT", "Framework", "Disabled", "ZenRT", "Unknown"}),
           "toggling changes only the construction list, never the selected one");

    const std::vector<std::string> allSelected{"cas", "cas.1", "cas", "Framework", "ZenRT"};
    const std::map<std::string, bool> allEnabled{{"cas", true}, {"cas.1", true}, {"Framework", true}, {"ZenRT", true}};
    expect(enabledEffectNames(allSelected, allEnabled) == allSelected, "with every entry enabled the selected list is built as it is");

    expect(effectFileNamesFor("Bloom", "") == std::vector<std::string>({"Bloom.fx", "Bloom"}), "an effect with no saved file is looked for by its name");
    expect(effectFileNamesFor("Bloom", "/gone/Bloom.fx") == std::vector<std::string>({"Bloom.fx", "Bloom"}), "a saved file of the effect's name adds no second name");
    expect(effectFileNamesFor("Bloom.2", "/gone/Bloom.fx") == std::vector<std::string>({"Bloom.fx", "Bloom.2.fx", "Bloom.2"}),
           "a second instance is looked for by its saved file's name first");
    expect(effectFileNamesFor("Grain", "FilmGrain.fx") == std::vector<std::string>({"FilmGrain.fx", "Grain.fx", "Grain"}),
           "a saved file given by its name alone is looked for by that name");

    const std::vector<std::string> folders{"/include", "/packs/a", "/packs/b"};
    const auto                     holding = [](std::vector<std::string> files) {
        return [files](const std::string& file) { return std::find(files.begin(), files.end(), file) != files.end(); };
    };
    expect(effectFileIn(folders, "Bloom.2", "/gone/Bloom.fx", holding({"/packs/b/Bloom.fx"})) == "/packs/b/Bloom.fx",
           "a second instance whose saved file is gone runs from the file of that name in a shader folder");
    expect(effectFileIn(folders, "Bloom", "/gone/Other.fx", holding({"/include/Bloom.fx", "/packs/b/Other.fx"})) == "/packs/b/Other.fx",
           "the saved file's name in a later folder is taken before the effect's name in an earlier one");
    expect(effectFileIn(folders, "Bloom", "/gone/Other.fx", holding({"/packs/a/Other.fx", "/packs/b/Other.fx"})) == "/packs/a/Other.fx",
           "of two folders holding the name the earlier one is taken");
    expect(effectFileIn(folders, "Bloom", "/gone/Other.fx", holding({"/packs/b/Bloom.fx"})) == "/packs/b/Bloom.fx",
           "with the saved file's name in no folder the effect's name is looked for");
    expect(effectFileIn(folders, "Bloom", "", holding({"/packs/a/Bloom"})) == "/packs/a/Bloom", "a file without the ending is found by the effect's name");
    expect(effectFileIn(folders, "Bloom", "/gone/Bloom.fx", holding({})).empty() && effectFileIn({}, "Bloom", "", holding({"/x/Bloom.fx"})).empty(),
           "a file in no folder is not found");

    if (failures != 0)
        return 1;
    std::printf("OK: the construction list follows the selection and the enabled states\n");
    return 0;
}

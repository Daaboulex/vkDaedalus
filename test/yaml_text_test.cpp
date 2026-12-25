#include "../src/launchers/yaml_text.hpp"

#include <cstdio>
#include <string>

using namespace vkBasalt;

static int failures = 0;

static void expect(bool ok, const std::string& what)
{
    if (!ok)
    {
        std::printf("FAIL %s\n", what.c_str());
        failures++;
    }
}

static void expectChange(const std::string& before, const std::optional<std::string>& value, const std::string& after, const std::string& what)
{
    std::string                      problem;
    const std::optional<std::string> changed = withYamlText(before, "system", "prefix_command", value, problem);
    expect(changed && *changed == after, what + ": " + (changed ? "got [" + *changed + "]" : problem));
}

static void expectRefused(const std::string& before, const std::string& what)
{
    std::string problem;
    expect(!withYamlText(before, "system", "prefix_command", "run", problem) && !problem.empty(), what);
}

static void expectText(const std::string& file, const std::optional<std::string>& value, const std::string& what)
{
    const YamlText read = yamlTextIn(file, "system", "prefix_command");
    expect(read.problem.empty() && read.value == value, what + ": " + (read.value ? "[" + *read.value + "]" : read.problem));
}

int main()
{
    const std::string game = "game:\n  exe: /games/aurora/start.sh\n";

    expectText(game, std::nullopt, "a file without the section has no text");
    expectText(game + "system:\n  gamemode: true\n", std::nullopt, "a section without the key has no text");
    expectText(game + "system:\n  prefix_command: env A=1 mangohud\n", "env A=1 mangohud", "a plain text");
    expectText(game + "system:\n  prefix_command: 'it''s \"quoted\"'\n", "it's \"quoted\"", "a text in single quotes");
    expectText(game + "system:\n  prefix_command: \"a\\tb\"\n", "a\tb", "a text in double quotes");
    expectText(game + "system:\n  prefix_command: env FIRST=1\n    SECOND=2 THIRD=3\n", "env FIRST=1 SECOND=2 THIRD=3", "a text its writer broke over two lines");
    expectText(game + "system:\n  prefix_command:\n", "", "a key with nothing behind it is an empty text");
    expectText(game + "system:\n  prefix_command: one\n  prefix_command: two\n", "two", "of a key written twice the last one counts, as for the launcher");
    expectText("", std::nullopt, "an empty file has no text");
    expect(!yamlTextIn("system: [\n", "system", "prefix_command").problem.empty(), "a broken file names a problem");
    expect(!yamlTextIn("system:\n  prefix_command: [a]\n", "system", "prefix_command").problem.empty(), "a list is no text");

    expectChange(game, "run", "system:\n  prefix_command: 'run'\n" + game, "a missing section is added before the first one");
    expectChange("system:\n  prefix_command: 'run'\n" + game, std::nullopt, game, "and leaves with its only key");
    expectChange(game + "system:\n  gamemode: true\n", "run", game + "system:\n  prefix_command: 'run'\n  gamemode: true\n", "a missing key is added to its section");
    expectChange(game + "system:\n  prefix_command: 'run'\n  gamemode: true\n", std::nullopt, game + "system:\n  gamemode: true\n", "and leaves alone");
    expectChange(game + "system: {}\n", "run", game + "system: \n  prefix_command: 'run'\n", "an empty section gets its first key");
    expectChange(game + "system:\nwine: {}\n", "run", game + "system:\n  prefix_command: 'run'\nwine: {}\n", "so does one with nothing behind it");
    expectChange(game + "system:\n  prefix_command: env FIRST=1\n    SECOND=2\n  gamemode: true\n", "env X=1 run",
                 game + "system:\n  prefix_command: 'env X=1 run'\n  gamemode: true\n", "a text over two lines is replaced whole");
    expectChange(game + "system:\n  prefix_command:\n", "run", game + "system:\n  prefix_command: 'run'\n", "a key with nothing behind it gets the text");
    expectChange(game + "system:\n  prefix_command: x # mine\n", "run", game + "system:\n  prefix_command: 'run' # mine\n", "a comment behind it stays");
    expectChange(game, "it's", "system:\n  prefix_command: 'it''s'\n" + game, "a quote in the text is doubled");
    expectChange(game, "a\nb \"c\" \\d", "system:\n  prefix_command: \"a\\x0ab \\\"c\\\" \\\\d\"\n" + game, "a line break is written as an escape");
    expectChange("", "run", "system:\n  prefix_command: 'run'\n", "an empty file gets its first section");
    expectChange("{}\n", "run", "system:\n  prefix_command: 'run'\n\n", "a file of an empty map gets its first section");
    expectChange("game:\n  name: Zażółć \xF0\x9F\x8E\xAE\nsystem:\n  prefix_command: old\n", "run", "game:\n  name: Zażółć \xF0\x9F\x8E\xAE\nsystem:\n  prefix_command: 'run'\n",
                 "letters of several bytes before it do not move the place");
    expectChange("\xEF\xBB\xBFsystem:\n  prefix_command: old\n", "run", "\xEF\xBB\xBFsystem:\n  prefix_command: 'run'\n", "nor does a byte order mark");
    expectChange(game, std::nullopt, game, "taking out what is not there changes nothing");

    expectRefused("game: {exe: a}\nsystem: {gamemode: true}\n", "a section in braces is refused");
    expectRefused("{game: {exe: a}}\n", "a file in braces is refused");
    expectRefused("- a\n- b\n", "a list is refused");
    expectRefused("system:\n  prefix_command: &p old\n  other: *p\n", "a text another key points at is refused");
    expectRefused("game: &loop\n  self: *loop\n  again: *loop\nsystem:\n  gamemode: true\n", "a file that points into itself is refused");
    expectRefused("game: [\n", "a broken file is refused");

    if (failures == 0)
        std::printf("yaml text: all cases passed\n");
    return failures == 0 ? 0 : 1;
}

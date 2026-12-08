#include "core/AppPaths.hpp"
#include "core/Console.hpp"
#include "core/TextUtils.hpp"

#include <cassert>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <string>

int main()
{
    // 1. UTF-8 French normalization & helpers in TextUtils.
    assert(TextUtils::toLowerUtf8("ÉPÉE D'ÂME À ŒIL ÇA") == "épée d'âme à œil ça");
    assert(TextUtils::containsInsensitive("Cotte Runique Écarlate", "écarlate"));
    assert(TextUtils::containsAny("Élan de Golem", {"gobelin", "golem"}));
    assert(!TextUtils::containsAny("Loup gris", {"dragon", "slime"}));
    assert(TextUtils::trim("   Dinotofu  \t\n") == "Dinotofu");
    assert(TextUtils::startsWith("church_oath_shield", "church_oath_"));
    assert(TextUtils::endsWith("hero__death_record.json", "__death_record.json"));
    assert(TextUtils::jsonEscape("A \"B\" \\ C") == "A \\\"B\\\" \\\\ C");

    // 2. AppPaths resolution works with explicit DINOTOFU_ROOT and falls back safely.
    {
        const std::filesystem::path fakeRoot = "/tmp/dinotofu_apppaths_test_root";
        std::error_code ec;
        std::filesystem::remove_all(fakeRoot, ec);
        std::filesystem::create_directories(fakeRoot / "assets" / "saves", ec);
        setenv("DINOTOFU_ROOT", fakeRoot.c_str(), 1);
        assert(AppPaths::projectRoot() == fakeRoot);
        assert(TextUtils::endsWith(AppPaths::savesRoot(), "assets/saves"));
        assert(TextUtils::endsWith(AppPaths::deadCharactersDirectory(), "assets/saves/characters/dead"));
        assert(TextUtils::endsWith(AppPaths::logsDirectory(), "logs"));
        unsetenv("DINOTOFU_ROOT");
        std::filesystem::remove_all(fakeRoot, ec);
    }

    // 3. Console pause modes and ANSI user toggle.
    Console::setPauseMode(ConsolePauseMode::Instant);
    assert(Console::getPauseMode() == ConsolePauseMode::Instant);
    assert(Console::getPauseModeLabel() == "instantané");
    const auto start = std::chrono::steady_clock::now();
    Console::pauseSeconds(2);
    const auto elapsedMs = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now() - start
    ).count();
    assert(elapsedMs < 200);

    Console::setPauseMode(ConsolePauseMode::Fast);
    assert(Console::getPauseModeLabel() == "rapide");
    Console::setPauseMode(ConsolePauseMode::Normal);
    assert(Console::getPauseModeLabel() == "normal");

    Console::setAnsiColorUserEnabled(false);
    assert(!Console::isAnsiColorUserEnabled());
    assert(!Console::isAnsiStylingEnabled());
    Console::setAnsiColorUserEnabled(true);
    assert(Console::isAnsiColorUserEnabled());

    std::cout << "CoreUtilitiesAndSettingsTest: PASS\n";
    return 0;
}

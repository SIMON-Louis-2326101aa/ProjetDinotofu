// EN: Boss power assessment, FireFlight/Hitogami special rules, defeat consequences/curses, victory titles, and boss selection menus.
// FR: Analyse de puissance des boss, règles spéciales FireFlight/Hitogami, conséquences/malédictions de défaite, titres de victoire et menus de sélection de boss.

#include "combat/modes/boss/BossPveRulesAndConsequences.hpp"

#include "boss/BossCatalog.hpp"
#include "combat/ally/RecruitedAllyAftermathSystem.hpp"
#include "combat/system/CombatClassSystem.hpp"
#include "core/Console.hpp"
#include "economy/Money.hpp"
#include "interface/TerminalInterface.hpp"
#include "interface/menu/common/MessageScreen.hpp"
#include "interface/menu/common/PagedMenu.hpp"
#include "interface/model/MenuScreen.hpp"
#include "item/equipment/EquipmentWeightRules.hpp"
#include "progression/DifficultyRules.hpp"
#include "progression/DndSystem.hpp"

#include <algorithm>
#include <cctype>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

namespace BossPveSupport
{
namespace
{
    std::string toLowerAscii(std::string value)
    {
        std::transform(value.begin(), value.end(), value.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        return value;
    }

    bool isAnyName(const std::string& name, const std::vector<std::string>& aliases)
    {
        for (const std::string& alias : aliases)
        {
            if (name == alias)
            {
                return true;
            }
        }

        return false;
    }


    class BossPveNarration
    {
    public:
        template <typename T>
        BossPveNarration& operator<<(const T& value)
        {
            current << value;
            return *this;
        }

        using StreamManipulator = std::ostream& (*)(std::ostream&);

        BossPveNarration& operator<<(StreamManipulator manipulator)
        {
            if (manipulator == static_cast<StreamManipulator>(std::endl<char, std::char_traits<char>>))
            {
                flushLine();
            }
            else
            {
                manipulator(current);
            }
            return *this;
        }

        std::vector<std::string> takeLines()
        {
            flushLine();
            return lines;
        }

    private:
        std::ostringstream current;
        std::vector<std::string> lines;

        void flushLine()
        {
            std::string line = current.str();
            while (!line.empty() && (line.back() == '\r' || line.back() == ' ' || line.back() == '\t'))
            {
                line.pop_back();
            }
            if (!line.empty())
            {
                lines.push_back(line);
            }
            current.str(std::string());
            current.clear();
        }
    };
}

    void showBossPveLines(
        const std::string& title,
        const std::string& screenId,
        const std::vector<std::string>& lines,
        bool waitAndClear
    )
    {
        if (!lines.empty())
        {
            MessageScreen::show(title, screenId, lines, waitAndClear);
        }
    }

    bool maybeTriggerFireFlightCheatPurgeAtSeventyFive(Boss& boss, Player& player, bool& alreadyTriggered)
    {
        if (alreadyTriggered || boss.getBossId() != 27 || boss.getMaxHp() <= 0 || boss.isDead())
        {
            return false;
        }

        if (boss.getHp() * 100 > boss.getMaxHp() * 75)
        {
            return false;
        }

        alreadyTriggered = true;
        const int cleared = player.clearActiveCheatPowersForFireFlight();
        if (cleared <= 0)
        {
            showBossPveLines(
                "INTERFACE FIREFLIGHT",
                "boss.fireflight.cheat_purge.empty",
                {
                    "FireFlight ouvre une interface que tu ne contrôles pas.",
                    "Seuil atteint : 75% de PV restants.",
                    "Il cherche des altérations actives... puis referme la fenêtre.",
                    "Aucun cheat actif à supprimer. Il sourit : \"Bien. Alors on peut continuer proprement.\""
                },
                false
            );
            return false;
        }

        showBossPveLines(
            "INTERFACE FIREFLIGHT",
            "boss.fireflight.cheat_purge.75",
            {
                "FireFlight s'arrête au moment exact où ses PV passent sous le seuil des 75%.",
                "Une fenêtre apparaît au-dessus de l'arène : [ACTIVE_CHEATS] -> PURGE.",
                "Il dit : \"Je tolère les traces. Pas les raccourcis qui jouent à ta place.\"",
                "Cheats actifs annulés pour ce combat : " + std::to_string(cleared) + ".",
                "État Altéré conservé : le passé reste écrit, mais les effets actifs viennent d'être coupés."
            },
            false
        );
        return true;
    }

    void maybeTriggerFireFlightCheatPurgeForParty(Boss& boss, std::vector<Player*>& party, bool& alreadyTriggered)
    {
        if (alreadyTriggered || boss.getBossId() != 27 || boss.getMaxHp() <= 0 || boss.isDead())
        {
            return;
        }

        if (boss.getHp() * 100 > boss.getMaxHp() * 75)
        {
            return;
        }

        alreadyTriggered = true;
        int cleared = 0;
        for (Player* member : party)
        {
            if (member != nullptr)
            {
                cleared += member->clearActiveCheatPowersForFireFlight();
            }
        }

        showBossPveLines(
            "INTERFACE FIREFLIGHT",
            "boss.fireflight.coop.cheat_purge.75",
            {
                "FireFlight coupe le tour de groupe au seuil des 75%.",
                "Interface : [PARTY_ACTIVE_CHEATS] -> PURGE.",
                "Il dit : \"Plus vous êtes nombreux, moins je laisse les raccourcis parler à votre place.\"",
                "Cheats actifs annulés dans le groupe : " + std::to_string(cleared) + ".",
                "Les personnages restent Altérés si leur histoire l'était déjà, mais les effets actifs sont neutralisés."
            },
            false
        );
    }

    bool maybeStartFireFlightMortalRuleWindow(
        Boss& boss,
        Random& random,
        int& remainingBossTurns,
        int& cooldownBossTurns,
        int combatTurnCount,
        bool coop,
        const std::string& targetName
    )
    {
        if (boss.getBossId() != 27 || boss.isDead() || boss.getMaxHp() <= 0)
        {
            return false;
        }
        if (remainingBossTurns > 0 || cooldownBossTurns > 0 || combatTurnCount < 2)
        {
            return false;
        }
        if (boss.getHp() * 100 > boss.getMaxHp() * 85)
        {
            return false;
        }

        int chance = 6;
        if (boss.getHp() * 100 <= boss.getMaxHp() * 50) chance += 2;
        if (boss.getHp() * 100 <= boss.getMaxHp() * 25) chance += 2;

        if (random.between(1, 100) > chance)
        {
            return false;
        }

        remainingBossTurns = 2;
        const std::string markedTarget = targetName.empty() ? "le joueur" : targetName;
        const std::string markedGroup = coop ? "tous ceux qui lui font face" : markedTarget;
        showBossPveLines(
            "MARQUE MORTELLE DE FIREFLIGHT",
            coop ? "boss.fireflight.coop.mortal_mark.start" : "boss.fireflight.mortal_mark.start",
            {
                coop
                    ? "FireFlight ne frappe pas tout de suite. Il sourit, puis ouvre la main vers tout le groupe adverse."
                    : "FireFlight ne frappe pas tout de suite. Il sourit, puis pointe " + markedTarget + " comme s'il choisissait une pièce sur un plateau.",
                "Une marque froide s'accroche au registre de " + markedGroup + " : pendant 2 tours de boss, chaque chute suit les règles de mortel.",
                "Ce n'est pas une difficulté sauvegardée. C'est une compétence ciblée sur le camp adverse, volontaire, faite pour provoquer la panique.",
                "Si un adversaire marqué tombe pendant cette fenêtre, le réveil non définitif habituel ne s'applique pas : la mort est définitive.",
                "FireFlight : \"Je ne change pas votre monde. Je change seulement la valeur de votre prochaine erreur. Deux tours. Ne tremblez pas.\""
            },
            false
        );
        return true;
    }

    void finishFireFlightMortalRuleBossTurn(int& remainingBossTurns, int& cooldownBossTurns, bool coop)
    {
        if (remainingBossTurns <= 0)
        {
            if (cooldownBossTurns > 0) --cooldownBossTurns;
            return;
        }

        --remainingBossTurns;
        if (remainingBossTurns <= 0)
        {
            cooldownBossTurns = 5;
            showBossPveLines(
                "MARQUE DISSIPÉE",
                coop ? "boss.fireflight.coop.mortal_mark.end" : "boss.fireflight.mortal_mark.end",
                {
                    coop
                        ? "Le registre cesse de grincer autour du groupe marqué."
                        : "Le registre cesse de grincer autour de la cible marquée.",
                    "La marque mortelle de FireFlight se dissipe, mais les mains restent crispées sur les armes.",
                    "FireFlight : \"Bien. Vous savez encore jouer quand la sauvegarde ne peut plus vous rassurer.\""
                },
                false
            );
        }
    }

    void displayFireFlightSpecialCharacterDialogue(const Player& player)
    {
        BossPveNarration narration;

        std::string name = toLowerAscii(player.getName());
        bool altered = player.isAlteredByCheats();

        narration << std::endl;
        narration << "FireFlight baisse légèrement la voix." << std::endl;

        if (isAnyName(name, {"louis"}))
        {
            narration << "Louis... là, ce n'est plus seulement un personnage." << std::endl;
            narration << "C'est la petite signature du créateur qui descend dans sa propre arène." << std::endl;
            narration << "Conseil du créateur : certains secrets ne se donnent pas dans les menus. Ils apparaissent quand tu reviens lire les registres après une victoire qui semblait inutile." << std::endl;
        }
        else if (isAnyName(name, {"fireflight", "fire flight"}))
        {
            narration << "FireFlight contre FireFlight..." << std::endl;
            narration << "Même le monde hésite à savoir lequel de nous deux est l'avatar et lequel tient vraiment le clavier." << std::endl;
            narration << "Conseil du créateur : quand une option paraît trop propre pour être vraie, cherche la ligne qui n'a pas été affichée." << std::endl;
        }
        else if (name == "hazak")
        {
            narration << "Hazak. Toujours l'ombre, toujours la lame, toujours cette façon de croire que gagner suffit." << std::endl;
            narration << "Je sais d'où tu viens. Une table, des dés, une histoire qui a refusé de rester dans un seul jeu." << std::endl;
            narration << "Indice : les morts récents ne sont pas toujours perdus pour un assassin qui comprend les ombres." << std::endl;
        }
        else if (name == "fail")
        {
            narration << "Fail... même ici, tu cherches sûrement comment transformer le problème en expérience dangereuse." << std::endl;
            narration << "Je préfère te prévenir : certaines instabilités deviennent plus fortes quand tu les traites comme des jouets." << std::endl;
            narration << "Indice : les noyaux instables n'aiment pas être conservés trop proprement." << std::endl;
        }
        else if (name == "aoi")
        {
            narration << "Aoi. Tu n'as pas besoin de parler fort pour que tes flammes soient entendues." << std::endl;
            narration << "Protège ton incantation. Le monde respecte parfois plus la patience que la puissance." << std::endl;
            narration << "Indice : une braise kitsune devient plus intéressante quand elle est gardée plutôt que vendue." << std::endl;
        }
        else if (name == "kanadé" || name == "kanade")
        {
            narration << "Kanadé. Je sais, ce combat t'énerve déjà." << std::endl;
            narration << "Mais même ta rage peut devenir une constellation si tu la laisses choisir sa forme." << std::endl;
            narration << "Indice : les effets zodiacaux aimeront rarement la stabilité parfaite." << std::endl;
        }
        else if (name == "skuro")
        {
            narration << "Skuro. Ta lame cherche toujours la matière avant la raison." << std::endl;
            narration << "Je ne vais pas te demander d'être doux. Juste de comprendre ce que tu découpes." << std::endl;
            narration << "Indice : certaines armures ne se brisent pas en tapant plus fort, mais en frappant au bon tour." << std::endl;
        }
        else if (name == "sanctus")
        {
            narration << "Sanctus. Toi, tu protèges même quand le monde préférerait te voir tomber." << std::endl;
            narration << "Garde cette lumière. Mais n'oublie pas qu'une protection devient une prison si tu ne choisis jamais d'avancer." << std::endl;
            narration << "Indice : Provocation et Posture de défense sont plus liées que beaucoup d'ennemis ne veulent l'admettre." << std::endl;
        }
        else if (name == "trexof")
        {
            narration << "Trexof. Assassin, calme, et probablement déjà en train de lire l'endroit où l'arène peut céder." << std::endl;
            narration << "Je te connais assez pour savoir que tu vas chercher la faille propre." << std::endl;
            narration << "Indice : les boss qui semblent punir une habitude révèlent souvent leur contre si tu changes de rythme deux tours avant l'ulti." << std::endl;
        }
        else if (name == "mattzelda")
        {
            narration << "Mattzelda. Même dans un combat final, tu réussirais presque à faire croire que tout ça est une blague." << std::endl;
            narration << "Mais je sais ce que ce nom représente : un pote que le jeu n'a pas voulu transformer en simple statistique." << std::endl;
            narration << "Indice : les colosses gagnent parfois plus en encaissant le bon coup qu'en cherchant le plus gros chiffre." << std::endl;
        }
        else if (name == "hestia")
        {
            narration << "Hestia..." << std::endl;
            narration << "Je vais être honnête : je n'ai pas vraiment envie de te voir tomber." << std::endl;
            narration << "Même derrière les dés, même derrière les règles, même derrière la création... il y a des personnages qu'on protège un peu trop." << std::endl;
            narration << "Indice : ton dôme n'est pas seulement une défense. Bien placé, il peut transformer un tour perdu en tour survivant." << std::endl;
        }
        else
        {
            narration << "Même si ton nom n'a pas de note personnelle dans mes fichiers, ta trace existe maintenant." << std::endl;
            narration << "Indice : un boss vaincu ne laisse pas seulement du butin. Certaines portes ne s'ouvrent qu'après sa chute." << std::endl;
        }

        if (altered)
        {
            narration << std::endl;
            narration << "Puis son regard accroche une cicatrice dans tes données." << std::endl;

            if (isAnyName(name, {"louis"}))
            {
                narration << "Louis... tricher avec ton propre reflet, c'est presque drôle. Presque." << std::endl;
                narration << "Tu voulais aider la création, ou seulement éviter qu'elle te réponde ?" << std::endl;
            }
            else if (isAnyName(name, {"fireflight", "fire flight"}))
            {
                narration << "FireFlight altéré. Voilà donc ce que ça donne quand le créateur laisse une commande ouverte dans sa propre poche." << std::endl;
                narration << "Je ne vais pas effacer la faute. Je vais la rendre intéressante." << std::endl;
            }
            else if (name == "hazak")
            {
                narration << "Hazak, tu sais mieux que personne qu'un contrat avec l'ombre finit toujours par réclamer une ligne en plus." << std::endl;
                narration << "Tes raccourcis ne t'ont pas rendu plus discret. Ils ont rendu ton ombre plus bavarde." << std::endl;
            }
            else if (name == "fail")
            {
                narration << "Fail, évidemment que tu as touché à l'interdit. Le problème, c'est que cette expérience-là a touché en retour." << std::endl;
                narration << "Ton altération n'est pas une réussite. C'est un résultat qui n'a pas encore explosé." << std::endl;
            }
            else if (name == "aoi")
            {
                narration << "Aoi, tes flammes n'aiment pas cette trace dans tes données." << std::endl;
                narration << "Une incantation tremble quand la main qui la porte a déjà forcé une règle." << std::endl;
            }
            else if (name == "kanadé" || name == "kanade")
            {
                narration << "Kanadé, même les étoiles refusent de servir de prétexte à une triche." << std::endl;
                narration << "Ta rage est légitime. Ton altération, elle, devra être assumée." << std::endl;
            }
            else if (name == "skuro")
            {
                narration << "Skuro, ce n'est pas la première fois qu'une lame veut couper la règle au lieu de l'ennemi." << std::endl;
                narration << "Mais ici, même la violence garde une mémoire." << std::endl;
            }
            else if (name == "sanctus")
            {
                narration << "Sanctus, une protection obtenue par raccourci protège moins bien l'âme que le corps." << std::endl;
                narration << "Si ta lumière tremble, ce n'est pas parce qu'elle est faible. C'est parce qu'elle sait." << std::endl;
            }
            else if (name == "trexof")
            {
                narration << "Trexof, trouver une faille n'est pas pareil que survivre à son retour." << std::endl;
                narration << "Merci pour le test. Maintenant, survis au correctif." << std::endl;
            }
            else if (name == "mattzelda")
            {
                narration << "Mattzelda, même tes blagues ont l'air moins légères quand le personnage porte une trace altérée." << std::endl;
                narration << "Mais je te laisse une chance : fais-en une histoire, pas une excuse." << std::endl;
            }
            else if (name == "hestia")
            {
                narration << "Hestia... je voulais te protéger, pas te voir devenir une donnée altérée." << std::endl;
                narration << "Alors écoute bien : survivre compte plus que prouver quoi que ce soit. Même ici." << std::endl;
            }
            else
            {
                narration << "Tu as utilisé des raccourcis. Je ne vais pas faire semblant de ne pas l'avoir vu." << std::endl;
                narration << "Ce n'est pas une condamnation. C'est une annotation. Et les annotations, ici, peuvent mordre." << std::endl;
            }
        }

        narration << std::endl;

        showBossPveLines(
            "MESSAGE DE FIREFLIGHT",
            "boss.fireflight.special_character_dialogue",
            narration.takeLines()
        );
    }

    int estimateExpectedDamage(int minDamage, int maxDamage, int criticalDamage)
    {
        int normalAverage = (minDamage + maxDamage) / 2;
        return (normalAverage * 13 + criticalDamage * 4) / 20;
    }

    int estimatePlayerExpectedDamage(const Player& player)
    {
        int minDamage = player.getMinDamage();
        int maxDamage = player.getMaxDamage();
        int criticalDamage = player.getCriticalDamage();

        if (player.hasEquippedWeapon())
        {
            Weapon weapon = player.getEquippedWeapon();

            if (!weapon.isBroken())
            {
                minDamage += weapon.getMinDamageBonus();
                maxDamage += weapon.getMaxDamageBonus();
                criticalDamage += weapon.getCriticalBonus();
            }
        }

        return estimateExpectedDamage(minDamage, maxDamage, criticalDamage);
    }

    int estimateEquipmentStability(const Player& player)
    {
        int stability = 0;

        if (player.hasEquippedWeapon())
        {
            Weapon weapon = player.getEquippedWeapon();
            int weaponValue = weapon.getValue();

            if (!weapon.isBroken())
            {
                stability += weaponValue / 3;
            }
            else
            {
                stability += weaponValue / 10;
            }

            if (!weapon.isIndestructible() && weapon.getMaxDurability() > 0)
            {
                stability += std::max(0, weapon.getDurability()) * 4;
            }
        }

        if (player.hasEquippedArmor())
        {
            Armor armor = player.getEquippedArmor();
            int armorValue = armor.getValue();

            if (!armor.isBroken())
            {
                stability += armorValue / 3;
                stability += armor.getDamageReduction() * 18;
            }
            else
            {
                stability += armorValue / 10;
            }

            if (!armor.isIndestructible() && armor.getMaxDurability() > 0)
            {
                stability += std::max(0, armor.getDurability()) * 4;
            }
        }

        return stability;
    }

    int estimateDifficultyPressure(DifficultyMode difficulty)
    {
        switch (difficulty)
        {
            case DifficultyMode::Easy:
                return -120;

            case DifficultyMode::Hard:
                return 120;

            case DifficultyMode::Nightmare:
                return 220;

            case DifficultyMode::Lethal:
                return 260;

            case DifficultyMode::Normal:
            default:
                return 0;
        }
    }

    BossPowerRisk getRiskFromRatio(int ratioPercent)
    {
        if (ratioPercent >= 120)
        {
            return BossPowerRisk::PlayerAdvantage;
        }

        if (ratioPercent >= 95)
        {
            return BossPowerRisk::Balanced;
        }

        if (ratioPercent >= 75)
        {
            return BossPowerRisk::Risky;
        }

        if (ratioPercent >= 55)
        {
            return BossPowerRisk::MajorDanger;
        }

        return BossPowerRisk::ProbableExtermination;
    }

    std::string getPowerLabel(BossPowerRisk risk)
    {
        switch (risk)
        {
            case BossPowerRisk::PlayerAdvantage:
                return "avantage joueur";

            case BossPowerRisk::Balanced:
                return "combat équilibré";

            case BossPowerRisk::Risky:
                return "combat risqué";

            case BossPowerRisk::MajorDanger:
                return "danger majeur";

            case BossPowerRisk::ProbableExtermination:
            default:
                return "extermination probable";
        }
    }

    BossPowerAnalysis analyzeBossPower(const Player& player, const Boss& boss, DifficultyMode difficulty)
    {
        int playerDamagePressure = estimatePlayerExpectedDamage(player) * 28;
        int playerSurvival = player.getMaxHp() * 2;
        int playerResources = player.getHealingPotionCount() * 45 + player.getDamagePotionCount() * 30;
        int playerExperience = player.getLevel() * 24 + player.getBossesKilled() * 40;
        int playerEquipment = estimateEquipmentStability(player);

        int playerScore = playerDamagePressure
            + playerSurvival
            + playerResources
            + playerExperience
            + playerEquipment;

        int bossDamagePressure = estimateExpectedDamage(
            boss.getMinDamage(),
            boss.getMaxDamage(),
            boss.getCriticalDamage()
        ) * 34;
        int bossSurvival = boss.getMaxHp() * 3 / 2;
        int bossResources = boss.getHealingPotionCount() * 65 + boss.getDamagePotionCount() * 40;
        int bossUltimatePressure = boss.getMaxUltimateTurns() * 45 + boss.getMaxUltimateCooldown() * 8;
        int bossRegistryPressure = boss.getBossId() * 30;

        int bossScore = bossDamagePressure
            + bossSurvival
            + bossResources
            + bossUltimatePressure
            + bossRegistryPressure
            + estimateDifficultyPressure(difficulty);

        if (bossScore < 1)
        {
            bossScore = 1;
        }

        if (playerScore < 1)
        {
            playerScore = 1;
        }

        int ratioPercent = playerScore * 100 / bossScore;
        BossPowerRisk risk = getRiskFromRatio(ratioPercent);

        const int recommendedLevel = BossCatalog::getRecommendedLevel(boss.getBossId());
        const int missingLevels = recommendedLevel - player.getLevel();
        if (missingLevels >= 10)
        {
            ratioPercent = std::min(ratioPercent, 45);
            risk = BossPowerRisk::ProbableExtermination;
        }
        else if (missingLevels >= 6)
        {
            ratioPercent = std::min(ratioPercent, 65);
            if (risk != BossPowerRisk::ProbableExtermination)
            {
                risk = BossPowerRisk::MajorDanger;
            }
        }

        return BossPowerAnalysis{
            playerScore,
            bossScore,
            ratioPercent,
            risk
        };
    }

    std::string getResonanceLabel(int ratioPercent)
    {
        if (ratioPercent >= 120) return "stable";
        if (ratioPercent >= 95) return "incertaine";
        if (ratioPercent >= 75) return "fragile";
        if (ratioPercent >= 55) return "brisée par endroits";
        return "presque étouffée";
    }

    std::string getPowerWarningText(BossPowerRisk risk)
    {
        switch (risk)
        {
            case BossPowerRisk::PlayerAdvantage:
                return "Ton corps ne tremble pas. Pour une fois, l'arène semble te reconnaître comme une vraie menace.";
            case BossPowerRisk::Balanced:
                return "Le registre ne voit aucun vainqueur évident. Ce combat peut basculer sur une seule bonne décision.";
            case BossPowerRisk::Risky:
                return "Ton instinct hésite. Ce boss est prenable, mais une erreur pourrait coûter très cher.";
            case BossPowerRisk::MajorDanger:
                return "Ton corps comprend avant ton esprit : cette entité est au-dessus de toi. Ce n'est pas impossible... mais l'arène sent déjà le sang.";
            case BossPowerRisk::ProbableExtermination:
            default:
                return "Ton instinct te hurle de reculer. Cette chose ne ressemble pas à un adversaire. Elle ressemble à une fin de partie.";
        }
    }

    MenuScreen buildBossPowerAnalysisScreen(
        const Player& player,
        const Boss& boss,
        DifficultyMode difficulty,
        DeathRuleMode deathRule,
        const BossPowerAnalysis& analysis
    )
    {
        MenuScreen screen("ANALYSE DE PUISSANCE", "boss.power_analysis");
        screen.addLine("Le registre analyse la variation d'énergie devant toi...");
        screen.addLine("Il compare ton niveau, ton état, ton équipement, tes ressources et la pression dégagée par l'entité.");
        screen.addLine("");
        screen.addLine("Résonance de " + player.getName() + " : " + getResonanceLabel(analysis.ratioPercent) + ".");
        screen.addLine("Puissance estimée de l'entité : " + getPowerLabel(analysis.risk) + ".");
        screen.addLine(getPowerWarningText(analysis.risk));

        const int recommendedLevel = BossCatalog::getRecommendedLevel(boss.getBossId());
        screen.addLine("");
        screen.addLine("Niveau du personnage : " + std::to_string(player.getLevel())
            + " | Niveau conseillé : [" + std::to_string(recommendedLevel) + "].");
        if (player.getLevel() < recommendedLevel)
        {
            const int missingLevels = recommendedLevel - player.getLevel();
            if (boss.getBossId() == 27)
            {
                screen.addLine("FireFlight est marqué [255] : tu peux forcer la porte si elle est débloquée, mais le registre appelle ça un dernier test, pas un duel normal.");
            }
            else if (missingLevels >= 40)
            {
                screen.addLine("Avertissement de niveau : tu es très loin du palier conseillé (" + std::to_string(missingLevels) + " niveaux de retard). L'arène ressemble presque à un suicide volontaire.");
            }
            else if (missingLevels >= 10 || analysis.risk == BossPowerRisk::ProbableExtermination)
            {
                screen.addLine("Avertissement de niveau : écart massif (" + std::to_string(missingLevels) + " niveaux sous le palier conseillé). Combat extrêmement dangereux, quasi suicidaire sans préparation lourde.");
            }
            else if (missingLevels >= 6 || analysis.risk == BossPowerRisk::MajorDanger)
            {
                screen.addLine("Avertissement de niveau : tu es nettement sous le palier conseillé (" + std::to_string(missingLevels) + " niveaux de retard). Prépare potions, équipement et plan de secours.");
            }
            else
            {
                screen.addLine("Avertissement de niveau : tu es un peu sous le palier conseillé. C'est jouable, mais pas gratuit.");
            }
        }
        else
        {
            screen.addLine("Palier conseillé atteint ou dépassé : le risque réel dépend encore de l'équipement, des potions, de la difficulté et de ta stratégie.");
        }

        for (const std::string& readinessLine : DndSystem::buildBossReadinessWarningLines(player, boss))
        {
            screen.addLine(readinessLine);
        }

        if (DifficultyRules::isPermanentDeath(difficulty, deathRule))
        {
            screen.addLine("");
            screen.addLine("Mort définitive détectée.");
            if (player.getLevel() + 6 <= recommendedLevel)
            {
                screen.addLine("DANGER MORTEL IMMÉDIAT : avec " + std::to_string(recommendedLevel - player.getLevel())
                    + " niveau(x) de retard en Mort définitive, ce boss n'est PAS prenable — reculer est fortement recommandé.");
            }
            screen.addLine("Si tu meurs ici, ce personnage peut devenir une simple trace dans le registre des morts.");
        }

        if (!boss.isIdentityRevealed())
        {
            screen.addLine("");
            screen.addLine("Le nom reste brouillé, mais sa pression suffit déjà à salir les pages du registre.");
        }

        screen.setDisplayOnlyInput("Analyse de boss affichée sans saisie directe.");
        return screen;
    }

    void displayBossPowerAnalysis(
        const Player& player,
        const Boss& boss,
        DifficultyMode difficulty,
        DeathRuleMode deathRule,
        const BossPowerAnalysis& analysis
    )
    {
        TerminalInterface::renderMenuScreen(buildBossPowerAnalysisScreen(player, boss, difficulty, deathRule, analysis), false);
    }

    bool runFireFlightFinalTest(Player& player, Random& random)
    {
        MessageScreen::show(
            "TEST FINAL DU CRÉATEUR",
            "boss.fireflight.final_test.intro",
            {
                "FireFlight tombe. Puis le monde refuse de valider la victoire tout de suite.",
                "Tous les personnages créés par ce compte sont appelés comme des silhouettes figées.",
                "Même ton propre reflet apparaît de l'autre côté du champ de bataille.",
                "Les alliés non invoqués restent suspendus dans le temps, inanimés."
            },
            false
        );

        for (int round = 1; round <= 3 && !player.isDead(); ++round)
        {
            std::vector<std::string> lines;
            lines.push_back("Cycle final " + std::to_string(round) + "/3.");
            lines.push_back("4E_MUR::INTERFACE_BRISEE");
            lines.push_back("1 : Sentence céleste / Chasse sans lune / Dette royale");
            lines.push_back("2 : Couronne des ténèbres / Souffle de l'Origine / La forêt se souvient");
            lines.push_back("3 : Erreur critique : le récit se réécrit");
            lines.push_back("4 : Inversion des probabilités / Verdict des actes répétés");
            lines.push_back("5 : Sursis d'urgence : survivre trois tours");

            if (player.isAlteredByCheats())
            {
                lines.push_back("? : idontwanttodie");
                lines.push_back("? : whereismyplotarmor");
                lines.push_back("? : talktothedev");
                lines.push_back("Les anciens codes apparaissent dans l'interface comme des cicatrices, pas comme des solutions.");
            }

            int damage = 18 + random.between(8, 22) + player.getLevel() / 2;
            if (round == 2) damage += 8;
            if (round == 3) damage += 14;

            if (player.isInDefensePosture())
            {
                damage = damage * 75 / 100;
                lines.push_back("Ta posture réduit un peu le chaos, sans pouvoir l'annuler.");
            }

            const int hpBefore = player.getHp();
            player.takeDamage(damage);
            lines.push_back(player.getName() + " subit " + std::to_string(damage) + " dégâts de test final.");
            lines.push_back("PV : " + std::to_string(hpBefore) + " -> " + std::to_string(player.getHp()) + "/" + std::to_string(player.getMaxHp()) + ".");

            MessageScreen::show(
                "CYCLE FINAL " + std::to_string(round),
                "boss.fireflight.final_test.round." + std::to_string(round),
                lines,
                false
            );
        }

        if (player.isDead())
        {
            MessageScreen::show(
                "TEST FINAL ÉCHOUÉ",
                "boss.fireflight.final_test.defeat",
                {
                    "Le test final s'arrête.",
                    "Le monde n'a pas accepté ta version de la fin."
                },
                false
            );
            return false;
        }

        MessageScreen::show(
            "VICTOIRE RECONNUE",
            "boss.fireflight.final_test.success",
            {
                "FireFlight sourit.",
                "Cette fois, je n'ai plus de test à ajouter.",
                "Le test final reconnaît ta victoire."
            },
            false
        );
        return true;
    }


    int equipmentTransportCost(const Weapon& weapon)
    {
        switch (EquipmentWeightRules::getWeaponWeightClass(weapon))
        {
            case EquipmentWeightClass::Light: return 1;
            case EquipmentWeightClass::Heavy: return 3;
            case EquipmentWeightClass::Medium:
            default: return 2;
        }
    }

    int equipmentTransportCost(const Armor& armor)
    {
        switch (EquipmentWeightRules::getArmorWeightClass(armor))
        {
            case EquipmentWeightClass::Light: return 1;
            case EquipmentWeightClass::Heavy: return 3;
            case EquipmentWeightClass::Medium:
            default: return 2;
        }
    }


    GrinkaPostKoRecoveryResult recoverGrinkaStashAfterTeamVictory(Player& player, int availableCarryUnits)
    {
        GrinkaPostKoRecoveryResult result;
        result.remainingCarryUnits = std::max(0, availableCarryUnits);

        if (!player.hasGrinkaBossTheftPresent())
        {
            return result;
        }

        std::vector<std::string> lines = {
            "Grinka est tombée pendant ton inconscience : l'équipe cherche d'abord tes biens personnels identifiables avant le butin ordinaire.",
            "La capacité de transport reste une contrainte d'extraction, pas une limite d'inventaire à gérer quand tu es conscient."
        };

        std::vector<PostKoRecoveryCandidate> personalCandidates;
        if (player.hasGrinkaStolenWeapon())
        {
            const Weapon weapon = player.getGrinkaStolenWeapon();
            personalCandidates.push_back({
                "grinka_weapon",
                equipmentTransportCost(weapon),
                std::max(95, weapon.getAutomaticRecoveryPriorityScore()),
                true
            });
        }
        if (player.hasGrinkaStolenArmor())
        {
            const Armor armor = player.getGrinkaStolenArmor();
            personalCandidates.push_back({
                "grinka_armor",
                equipmentTransportCost(armor),
                std::max(95, armor.getAutomaticRecoveryPriorityScore()),
                true
            });
        }

        const PostKoRecoverySelection personalSelection =
            RecruitedAllyAftermathSystem::selectPostKoRecoveryCandidates(personalCandidates, result.remainingCarryUnits);
        result.remainingCarryUnits = personalSelection.remainingCarryUnits;

        for (const std::string& id : personalSelection.recoveredIds)
        {
            if (id == "grinka_weapon" && player.hasGrinkaStolenWeapon())
            {
                const Weapon weapon = player.getGrinkaStolenWeapon();
                if (player.recoverGrinkaStolenWeapon())
                {
                    result.recoveredWeapon = true;
                    lines.push_back("Bien personnel récupéré en priorité : " + weapon.getName() + ".");
                    player.recordCanonicalEvent(
                        "grinka_biens_recuperes",
                        weapon.getPersistentId().empty() ? "weapon:" + weapon.getName() : weapon.getPersistentId(),
                        "Arme exactement confisquée par Grinka puis récupérée physiquement par l'équipe après victoire post-KO.",
                        1);
                }
            }
            else if (id == "grinka_armor" && player.hasGrinkaStolenArmor())
            {
                const Armor armor = player.getGrinkaStolenArmor();
                if (player.recoverGrinkaStolenArmor())
                {
                    result.recoveredArmor = true;
                    lines.push_back("Bien personnel récupéré en priorité : " + armor.getName() + ".");
                    player.recordCanonicalEvent(
                        "grinka_biens_recuperes",
                        armor.getPersistentId().empty() ? "armor:" + armor.getName() : armor.getPersistentId(),
                        "Armure exactement confisquée par Grinka puis récupérée physiquement par l'équipe après victoire post-KO.",
                        1);
                }
            }
        }

        for (const std::string& id : personalSelection.deferredIds)
        {
            if (id == "grinka_weapon" && player.hasGrinkaStolenWeapon())
            {
                lines.push_back("Ton arme confisquée est localisée, mais l'équipe ne peut pas la transporter en plus de ton extraction : elle reste enregistrée comme encore à récupérer.");
            }
            else if (id == "grinka_armor" && player.hasGrinkaStolenArmor())
            {
                lines.push_back("Ton armure confisquée est localisée, mais elle est trop encombrante pour cette extraction : elle reste enregistrée comme encore à récupérer.");
            }
        }

        // Money is treated as one compact secured pouch in this aftermath layer. We deliberately
        // avoid coin-by-coin encumbrance: this system exists to prevent magical hauling, not to
        // turn ordinary inventory management into a weight simulator.
        if (player.getGrinkaStolenGold() > 0)
        {
            // Keep one remaining unit for the boss fragment when possible: exact personal gear and
            // notable/unique boss salvage rank above ordinary currency in an automatic extraction.
            const int reservedForBossFragment = result.remainingCarryUnits > 0 ? 1 : 0;
            if (result.remainingCarryUnits - reservedForBossFragment >= 1)
            {
                result.recoveredGold = player.recoverGrinkaStolenGold();
                if (result.recoveredGold > 0)
                {
                    --result.remainingCarryUnits;
                    lines.push_back("Bourse confisquée récupérée : " + Money::formatEconomyUnits(result.recoveredGold) + ".");
                    player.recordCanonicalEvent(
                        "grinka_biens_recuperes",
                        "money:jour_" + std::to_string(player.getWorldDaysElapsed()),
                        "Argent précédemment confisqué par Grinka récupéré physiquement par l'équipe.",
                        result.recoveredGold);
                }
            }
            else
            {
                lines.push_back("La bourse confisquée reste enregistrée : l'équipe garde sa dernière place de transport pour le fragment notable du boss.");
            }
        }

        if (result.recoveredWeapon || result.recoveredArmor)
        {
            player.grantTitle("Rends-moi ça.");
        }

        result.stashStillPresent = player.hasGrinkaBossTheftPresent();
        lines.push_back(result.stashStillPresent
            ? "Une partie de tes biens reste encore liée à Grinka : rien n'est supprimé ni recréé artificiellement."
            : "Tous les biens personnels encore enregistrés chez Grinka ont été récupérés.");

        MessageScreen::show(
            "BIENS DE GRINKA",
            "boss.grinka.post_ko_stash_recovery",
            lines,
            false);

        return result;
    }

    void applyGrinkaVictoryPenalty(Player& player, Random& random)
    {
        std::vector<std::string> lines;
        lines.push_back("Conséquence : Dette royale encaissée");
        lines.push_back("Boss : Grinka");
        lines.push_back("Effet visible : Volé par un boss si un bien est conservé par Grinka");
        lines.push_back("Récupération future : rebattre Grinka pour réclamer ce qui a été pris");
        lines.push_back("Grinka a gagné. Ses taxes ne sont plus une menace de combat : elles deviennent réelles.");

        int gold = player.getInventory().getEconomyUnits();

        if (gold > 0)
        {
            int stolenGold = std::max(1, gold * random.between(20, 45) / 100);
            if (stolenGold > gold)
            {
                stolenGold = gold;
            }

            player.getInventory().spendEconomyUnits(stolenGold);
            player.recordGrinkaGoldTheft(stolenGold);
            lines.push_back("Argent confisqué : " + Money::formatEconomyUnits(stolenGold) + ".");
        }
        else
        {
            int xpLoss = 20 + player.getLevel() * 8;
            player.loseExperience(xpLoss);
            lines.push_back("Tu n'avais pas d'argent sur toi.");
            lines.push_back("Grinka transforme la dette en humiliation administrative : perte de " + std::to_string(xpLoss) + " XP.");
        }

        if (!player.hasEquipmentProtection() && player.hasEquippedWeapon() && random.between(1, 100) <= 25)
        {
            Weapon stolenWeapon = player.getEquippedWeapon();
            if (!stolenWeapon.canChangeOwner())
            {
                lines.push_back(stolenWeapon.getName() + " reste lié à son propriétaire : Grinka ne peut pas le confisquer.");
            }
            else
            if (player.destroyEquippedWeapon())
            {
                player.recordGrinkaStolenWeapon(stolenWeapon);
                player.recordHistoricalEvent(
                    "equipment_lost",
                    stolenWeapon.getPersistentId().empty() ? "weapon:" + stolenWeapon.getName() : stolenWeapon.getPersistentId(),
                    "Équipement confisqué : " + stolenWeapon.getName() + " volé par Grinka après une défaite (récupération possible).",
                    true
                );
                lines.push_back("Un collecteur gobelin repart avec ton arme équipée.");
            }
        }

        if (!player.hasEquipmentProtection() && player.hasEquippedArmor() && random.between(1, 100) <= 18)
        {
            Armor stolenArmor = player.getEquippedArmor();
            if (!stolenArmor.canChangeOwner())
            {
                lines.push_back(stolenArmor.getName() + " reste liée à son propriétaire : Grinka ne peut pas la confisquer.");
            }
            else
            if (player.destroyEquippedArmor())
            {
                player.recordGrinkaStolenArmor(stolenArmor);
                player.recordHistoricalEvent(
                    "equipment_lost",
                    stolenArmor.getPersistentId().empty() ? "armor:" + stolenArmor.getName() : stolenArmor.getPersistentId(),
                    "Équipement confisqué : " + stolenArmor.getName() + " volé par Grinka après une défaite (récupération possible).",
                    true
                );
                lines.push_back("Un autre collecteur arrache une pièce majeure de ton armure équipée.");
            }
        }

        lines.push_back("Dette négative : impossible");
        lines.push_back("Aucune dette ne descend sous zéro : Grinka vole ce qui existe, pas ce qui n'existe pas.");
        MessageScreen::show("DETTE ROYALE ENCAISSÉE", "boss.grinka.victory_penalty", lines, false);
    }

    void applyZelefVictoryPenalty(Player& player, int maxHpBeforeFight)
    {
        int lostMaxHp = maxHpBeforeFight - player.getMaxHp();

        if (lostMaxHp <= 0)
        {
            lostMaxHp = std::max(5, maxHpBeforeFight / 20);
            player.reduceMaxHp(lostMaxHp);
        }

        player.recordZelefCorrosionLoss(lostMaxHp);

        PlayerCurse curse;
        curse.id = "zelef_black_blood_stain";
        curse.name = "Souillure de sang noir de Zelef";
        curse.severity = "majeure";
        curse.origin = "Défaite contre Zelef";
        curse.description = "La corrosion de Zelef ne vole pas seulement des PV maximum : elle laisse une trace sombre qui refuse les rites ordinaires.";
        curse.removalHint = "rebattre Zelef : seul le sang noir affronté à sa source rend la souillure muette.";
        curse.symptomCategories = "corruption,health,spirit";
        curse.discoveredSymptomCategories = "";
        curse.excludedSymptomCategories = "";
        curse.diagnosisLevel = 0;
        curse.appliedAtDay = player.getWorldDaysElapsed();
        curse.expiresAtDay = -1;
        curse.exorcismProgress = 0;
        curse.exorcismRequiredVisits = 0;
        curse.curseLevel = 2;
        curse.maxCurseLevel = 2;
        curse.evolvesOverTime = false;
        curse.escalationIntervalDays = 0;
        curse.nextEscalationDay = -1;
        curse.churchRemovalMaxLevel = 0;
        curse.becomesSpecialRemovalWhenTooHigh = false;
        curse.removableByChurch = false;
        curse.bossIdRequiredToBreak = 2;
        curse.lifeLong = false;
        player.addOrRefreshCurse(curse);
        const bool titleUnlocked = player.grantTitle("Porteur de trace");

        std::vector<std::string> zelefLines = {
                "Conséquence : corrosion ancrée",
                "Boss : Zelef",
                "PV maximum retenus : " + std::to_string(lostMaxHp),
                "Effet visible : Corrosion présente",
                "Trace maudite : ????? tant que l'église ne l'a pas diagnostiquée.",
                "Récupération future : rebattre Zelef pour récupérer les PV maximum volés et faire taire la souillure",
                "Ancrage : la souillure reste sur le personnage même hors combat, jusqu'à ce que Zelef soit rebattu.",
                "Zelef a gagné. La corrosion ne quitte pas entièrement ton corps.",
                "Si tu bats Zelef lors d'un prochain affrontement, tu pourras récupérer ce qu'il t'a pris."
        };
        if (titleUnlocked)
        {
            zelefLines.push_back("Titre obtenu : Porteur de trace.");
        }

        MessageScreen::show(
            "CORROSION ANCRÉE",
            "boss.zelef.victory_penalty",
            zelefLines,
            false
        );
    }

    void showNonCursingBossDefeatReminder(const Boss& boss)
    {
        MessageScreen::show(
            "DÉFAITE CONTRE UN BOSS",
            "boss.defeat.no_automatic_curse",
            {
                "Conséquence : défaite de boss enregistrée.",
                "Boss : " + boss.getName(),
                "Règle actuelle : tous les boss ne posent pas une malédiction.",
                "Seules les entités réellement obscures, corruptrices ou capables de maudire peuvent laisser une trace persistante."
            },
            false
        );
    }

    void applyLyknirVictoryCurse(Player& player)
    {
        const bool alreadyMarked = player.hasActiveCurse("lyknir_prey_mark");
        player.recordLyknirDefeatCurse();
        const bool titleUnlocked = player.grantTitle("Porteur de trace");

        std::vector<std::string> lyknirLines = {
            "Conséquence : malédiction de chasse",
            "Boss : Lyknir",
            "Effet visible : Marque de proie de Lyknir",
            "Durée : indéfinie tant que Lyknir n'est pas vaincu.",
            "Église : diagnostic possible, exorcisme impossible.",
            "Récupération future : rebattre Lyknir et reprendre ta place de chasseur."
        };
        if (titleUnlocked)
        {
            lyknirLines.push_back("Titre obtenu : Porteur de trace.");
        }

        MessageScreen::show(
            alreadyMarked ? "MARQUE DE PROIE RENFORCÉE" : "MARQUE DE PROIE",
            "boss.lyknir.victory_curse",
            lyknirLines,
            false
        );
    }

    struct BossDefeatCurseBlueprint
    {
        int bossId = 0;
        std::string id;
        std::string name;
        std::string origin;
        std::string description;
        std::string removalHint;
        std::string categories;
        int level = 1;
        int maxLevel = 1;
        bool evolves = false;
        int escalationIntervalDays = 0;
    };

    bool getBossDefeatCurseBlueprint(const Boss& boss, BossDefeatCurseBlueprint& blueprint)
    {
        switch (boss.getBossId())
        {
            case 6:
                blueprint = {
                    6,
                    "azelanos_shadow_crown",
                    "Couronne obscure d'Azelanos",
                    "Défaite contre l'Avatar d'Azelanos",
                    "Un morceau de couronne d'ombre reste posé derrière les pensées. Il alourdit la défense, la magie et la résistance morale.",
                    "vaincre l'Avatar d'Azelanos et laisser la couronne se fissurer à sa source.",
                    "corruption,spirit,defense,mana",
                    2,
                    4,
                    true,
                    3
                };
                return true;
            case 9:
                blueprint = {
                    9,
                    "inakari_false_reflection",
                    "Reflet mensonger d'Inakari",
                    "Défaite contre le Reflet d'Inakari",
                    "Un miroir minuscule reste dans le regard. Les gestes, la chance et les réactions sociales deviennent moins fiables.",
                    "vaincre Inakari et briser le reflet qui a appris ton visage.",
                    "hallucination,precision,luck,social",
                    1,
                    3,
                    true,
                    4
                };
                return true;
            case 11:
                blueprint = {
                    11,
                    "anomaly_interface_desync",
                    "Désynchronisation de l'Anomalie",
                    "Défaite contre l'Anomalie",
                    "L'Anomalie accroche une erreur persistante au personnage : l'interface peut clignoter, mentir, mélanger les cibles, provoquer le joueur, afficher des caractères corrompus ou faire croire à un faux PvE, même hors combat.",
                    "rebattre l'Anomalie pour forcer l'interface à reconnaître la vraie cible.",
                    "interface,hallucination,spirit,precision,social,corruption",
                    3,
                    5,
                    true,
                    2
                };
                return true;
            case 36:
                blueprint = {
                    36,
                    "anomaly_source_core_desync",
                    "Désynchronisation de la Source",
                    "Défaite contre la Source stable de l'Anomalie",
                    "La Source ne crée plus seulement des parasites : elle inscrit une erreur stable dans la perception du personnage. Hors combat, l'interface peut se décaler, choisir de faux intitulés, provoquer, masquer une option ou afficher une cible impossible.",
                    "rebattre la Source stable de l'Anomalie pour dissiper l'erreur dans l'air et les textures.",
                    "interface,hallucination,spirit,precision,social,corruption",
                    4,
                    6,
                    true,
                    1
                };
                return true;
            case 17:
                blueprint = {
                    17,
                    "luna_onyrae_waking_eclipse",
                    "Éclipse onirique persistante",
                    "Défaite contre le Fragment de Luna / Onyrae",
                    "Le rêve ne s'arrête plus exactement au réveil. Les cauchemars, la magie et la perception restent fissurés.",
                    "vaincre le fragment lunaire et laisser le rêve accepter la fin du combat.",
                    "sleep,hallucination,spirit,mana",
                    2,
                    4,
                    true,
                    3
                };
                return true;
            case 24:
                blueprint = {
                    24,
                    "aldebaroth_abyss_grudge",
                    "Rancune abyssale d'Aldebaroth",
                    "Défaite contre Aldebaroth",
                    "Le négatif du monde trouve une accroche dans le corps. La santé, l'attaque, l'aura sociale et l'esprit deviennent plus lourds à porter.",
                    "vaincre Aldebaroth et faire taire la rancune à sa source.",
                    "corruption,spirit,health,attack,social",
                    3,
                    4,
                    true,
                    3
                };
                return true;
            case 35:
                blueprint = {
                    35,
                    "velyssia_split_mirror",
                    "Reflet fendu de Velyssia",
                    "Défaite contre les Jumelles du Miroir Fendu",
                    "Une version mensongère du personnage répond parfois avant lui. Les reflets sociaux, la précision et la chance deviennent instables.",
                    "vaincre les Jumelles et obliger vérité et mensonge à se séparer.",
                    "hallucination,social,precision,luck",
                    2,
                    3,
                    true,
                    4
                };
                return true;
            default:
                return false;
        }
    }

    PlayerCurse createBossLockedCurse(Player& player, const BossDefeatCurseBlueprint& blueprint)
    {
        PlayerCurse curse;
        curse.id = blueprint.id;
        curse.name = blueprint.name;
        curse.severity = blueprint.level >= 3 ? "majeure" : (blueprint.level == 2 ? "moyenne" : "mineure");
        curse.origin = blueprint.origin;
        curse.description = blueprint.description;
        curse.removalHint = blueprint.removalHint;
        curse.symptomCategories = blueprint.categories;
        curse.discoveredSymptomCategories = "";
        curse.excludedSymptomCategories = "";
        curse.diagnosisLevel = 0;
        curse.appliedAtDay = player.getWorldDaysElapsed();
        curse.expiresAtDay = -1;
        curse.exorcismProgress = 0;
        curse.exorcismRequiredVisits = 0;
        curse.curseLevel = std::max(1, blueprint.level);
        curse.maxCurseLevel = std::max(curse.curseLevel, blueprint.maxLevel);
        curse.evolvesOverTime = blueprint.evolves;
        curse.escalationIntervalDays = blueprint.evolves ? std::max(1, blueprint.escalationIntervalDays) : 0;
        curse.nextEscalationDay = blueprint.evolves ? player.getWorldDaysElapsed() + curse.escalationIntervalDays : -1;
        curse.churchRemovalMaxLevel = 0;
        curse.becomesSpecialRemovalWhenTooHigh = false;
        curse.highLevelRemovalHint = blueprint.removalHint;
        curse.removableByChurch = false;
        curse.bossIdRequiredToBreak = blueprint.bossId;
        curse.lifeLong = false;
        return curse;
    }

    bool applyConfiguredBossDefeatCurse(Player& player, const Boss& boss)
    {
        BossDefeatCurseBlueprint blueprint;
        if (!getBossDefeatCurseBlueprint(boss, blueprint))
        {
            return false;
        }

        const bool alreadyActive = player.hasActiveCurse(blueprint.id);
        PlayerCurse curse = createBossLockedCurse(player, blueprint);
        player.addOrRefreshCurse(curse);
        const bool titleUnlocked = player.grantTitle("Porteur de trace");

        std::vector<std::string> lines = {
            "Conséquence : malédiction de boss",
            "Boss : " + boss.getName(),
            "Effet visible : " + blueprint.name,
            "Durée : indéfinie tant que la source n'est pas vaincue.",
            "Ancrage : la trace reste sur le personnage même hors combat, jusqu'à ce que ce boss soit rebattu.",
            "Église : diagnostic possible, exorcisme impossible tant que la source reste debout.",
            "Récupération future : " + blueprint.removalHint
        };

        if (boss.getBossId() == 11 || boss.getBossId() == 36)
        {
            lines.push_back("Perturbation spéciale : l'interface peut afficher de fausses cibles, un faux combat PvE, des caractères corrompus, des provocations ou une impression de te battre contre toi-même.");
            lines.push_back("Symptôme récurrent : trouble de la vision — puis vérifie deux fois qui est vraiment devant toi, même hors combat.");
            if (boss.getBossId() == 36)
            {
                lines.push_back("Source : cette version est stable juste assez longtemps pour être combattue ; si elle gagne, la trace est plus profonde que celle du fragment précoce.");
            }
        }
        if (titleUnlocked)
        {
            lines.push_back("Titre obtenu : Porteur de trace.");
        }

        MessageScreen::show(
            alreadyActive ? "MALÉDICTION RAVIVÉE" : "MALÉDICTION ACCROCHÉE",
            "boss.defeat.configured_curse." + std::to_string(boss.getBossId()),
            lines,
            false
        );

        return true;
    }

    void applyBossVictoryConsequenceAfterDefeat(
        Player& player,
        const Boss& boss,
        Random& random,
        int playerMaxHpBeforeFight,
        bool showNonCursingReminder
    )
    {
        if (boss.getBossId() == 1 || boss.getBossId() == 3)
        {
            if (showNonCursingReminder)
            {
                showNonCursingBossDefeatReminder(boss);
            }
            return;
        }

        if (boss.getBossId() == 2)
        {
            applyZelefVictoryPenalty(player, playerMaxHpBeforeFight);
            return;
        }

        if (boss.getBossId() == 5)
        {
            applyGrinkaVictoryPenalty(player, random);
            return;
        }

        if (boss.getBossId() == 4)
        {
            applyLyknirVictoryCurse(player);
            return;
        }

        applyConfiguredBossDefeatCurse(player, boss);
    }

    void recoverConfiguredBossCurseAfterVictory(Player& player, const Boss& boss)
    {
        BossDefeatCurseBlueprint blueprint;
        if (!getBossDefeatCurseBlueprint(boss, blueprint))
        {
            return;
        }

        if (!player.hasActiveCurse(blueprint.id))
        {
            return;
        }

        const int removedCurses = player.removeCursesLockedByBoss(boss.getBossId());
        if (removedCurses <= 0)
        {
            return;
        }

        std::vector<std::string> lines = {
            "Récupération : malédiction de boss rompue",
            "Boss : " + boss.getName(),
            "Effet retiré : " + blueprint.name,
            "La source a été affrontée en vrai : la trace n'a plus assez d'autorité pour rester."
        };

        if (boss.getBossId() == 11 || boss.getBossId() == 36)
        {
            lines.push_back("L'interface tremble une dernière fois, puis rend la vraie cible au joueur.");
            if (boss.getBossId() == 36)
            {
                lines.push_back("La Source ne meurt pas : elle se dissipe dans l'air et les textures, comme un décor qui refuse de rester chargé.");
            }
        }

        MessageScreen::show(
            "SOURCE BRISÉE",
            "boss.victory.configured_curse_recovered." + std::to_string(boss.getBossId()),
            lines,
            false
        );
    }


    bool hasCurseLockedByBoss(const Player& player, int bossId)
    {
        if (bossId <= 0)
        {
            return false;
        }

        for (const PlayerCurse& curse : player.getActiveCurses())
        {
            if (curse.bossIdRequiredToBreak == bossId)
            {
                return true;
            }
        }

        return false;
    }

    bool wouldHaveDefeatedBoss(const Player& player, int currentBossId, int searchedBossId)
    {
        if (currentBossId == searchedBossId)
        {
            return true;
        }
        const std::vector<int>& defeated = player.getDefeatedBossIds();
        return std::find(defeated.begin(), defeated.end(), searchedBossId) != defeated.end();
    }

    bool wouldHaveDefeatedEveryBossExceptFinal(const Player& player, int currentBossId, int finalBossId)
    {
        const int maximumBossId = BossCatalog::getMaximumBossId();
        for (int id = 1; id <= maximumBossId; ++id)
        {
            if (id == finalBossId)
            {
                continue;
            }
            if (!wouldHaveDefeatedBoss(player, currentBossId, id))
            {
                return false;
            }
        }
        return true;
    }

    bool wouldHaveDefeatedEveryBossIncludingFinal(const Player& player, int currentBossId)
    {
        const int maximumBossId = BossCatalog::getMaximumBossId();
        for (int id = 1; id <= maximumBossId; ++id)
        {
            if (!wouldHaveDefeatedBoss(player, currentBossId, id))
            {
                return false;
            }
        }
        return true;
    }

    std::string bossVictoryTitleForId(int bossId)
    {
        switch (bossId)
        {
            case 1: return "Briseur de chaînes célestes";
            case 2: return "Survivant du sang noir";
            case 3: return "Fissure du dernier rempart";
            case 4: return "Proie qui mord";
            case 5: return "Voleur de reine";
            case 6: return "Couronne brisée";
            case 7: return "Écaille de tempête";
            case 8: return "Ami des forêts furieuses";
            case 9: return "Renard du vrai reflet";
            case 10: return "Acquitté du silence";
            case 11: return "Erreur de surface";
            case 12: return "Minute volée";
            case 13: return "Nom sous les os";
            case 14: return "Survivant de la guerre";
            case 15: return "Cœur non soumis";
            case 16: return "Justiciable debout";
            case 17: return "Éveillé du cauchemar";
            case 18: return "Main des quatre éléments";
            case 19: return "Humain hors du registre";
            case 20: return "Chance retournée";
            case 21: return "Passe-seuil";
            case 22: return "Sujet sans royaume";
            case 23: return "Nom donné à l'inconnu";
            case 24: return "Rancune éteinte";
            case 25: return "Entre création et ruine";
            case 26: return "Écho d'univers";
            case 27: return "Regard du créateur";
            case 36: return "Source dissipée";
            case 28: return "Respiration volée";
            case 29: return "Clou retiré";
            case 30: return "Destin écarté";
            case 31: return "Berger des âmes";
            case 32: return "Briseur de horde";
            case 33: return "Sang royal refusé";
            case 34: return "Filet arraché";
            case 35: return "Vérité sans miroir";
            default: return "";
        }
    }

    void grantBossVictoryTitles(Player& player, const Boss& boss, bool coopParticipant)
    {
        std::vector<std::string> obtained;
        auto grant = [&](const std::string& title) {
            if (!title.empty() && player.grantTitle(title))
            {
                obtained.push_back(title);
            }
        };

        const bool hadBossLockedCurse = hasCurseLockedByBoss(player, boss.getBossId());
        grant("Tombeur de boss");
        grant(bossVictoryTitleForId(boss.getBossId()));

        const int finalBossId = 27;
        if (boss.getBossId() != finalBossId
            && wouldHaveDefeatedEveryBossExceptFinal(player, boss.getBossId(), finalBossId))
        {
            grant("Avant la dernière porte");
            grant("Une invitation ?");
        }
        if (boss.getBossId() == finalBossId && wouldHaveDefeatedEveryBossIncludingFinal(player, boss.getBossId()))
        {
            grant("Celui qui a tout vaincu");
            grant("La fin ???");
        }

        if (boss.getBossId() == 2 && (player.hasActiveCurse("zelef_black_blood_stain") || player.hasZelefCorrosionPresent()))
        {
            grant("Sang noir rendu");
        }
        if (boss.getBossId() == 5 && (player.hasGrinkaStolenWeapon() || player.hasGrinkaStolenArmor()))
        {
            // The exact stolen snapshot still exists at victory time. Personal victory recovers it
            // immediately below, so this title reflects a real confiscated item rather than generic loot.
            grant("Rends-moi ça.");
        }
        if (hadBossLockedCurse)
        {
            grant("Exorcisé par revanche");
            grant("Ancre brisée");
        }
        if (boss.getBossId() == 11)
        {
            grant("Débogueur de cauchemar");
            grant("Menu qui répond");
        }
        if (boss.getBossId() == 36)
        {
            grant("Texture qui respire");
            grant("Source dissipée");
        }
        if (coopParticipant)
        {
            grant("Partage de prime propre");
            if (hadBossLockedCurse)
            {
                grant("Compagnon de revanche");
            }
        }

        if (obtained.empty())
        {
            return;
        }

        std::vector<std::string> lines;
        lines.push_back("La carte du personnage révèle de nouveaux titres. Les titres secrets obtenus ne restent plus en ????.");
        for (const std::string& title : obtained)
        {
            lines.push_back("Titre obtenu : " + title + ".");
        }

        showBossPveLines(
            "TITRES DE BOSS",
            "boss.victory.titles." + std::to_string(boss.getBossId()),
            lines
        );
    }

    int getHitogamiRevivePercent(DifficultyMode difficulty)
    {
        switch (difficulty)
        {
            case DifficultyMode::Easy:
                return 10;
            case DifficultyMode::Hard:
                return 18;
            case DifficultyMode::Nightmare:
                return 22;
            case DifficultyMode::Lethal:
                return 25;
            case DifficultyMode::Normal:
            default:
                return 15;
        }
    }

    void maybeReviveHitogamiOnce(Boss& boss, bool& alreadyRevived, DifficultyMode difficulty, bool showMessage)
    {
        if (boss.getBossId() != 19 || alreadyRevived || !boss.isDead())
        {
            return;
        }

        alreadyRevived = true;
        int revivePercent = getHitogamiRevivePercent(difficulty);
        boss.reviveWithHealthPercentage(revivePercent);

        if (showMessage)
        {
            MessageScreen::show(
                "ÉCHO D'HITOGAMI",
                "boss.hitogami.revive_once",
                {
                    "Hitogami tombe à genoux.",
                    "Pendant une seconde, le combat semble terminé.",
                    "Puis il respire encore.",
                    "Tu n'es pas spécial parce que tu tombes.",
                    "Tu es spécial parce que tu te relèves.",
                    "L'écho d'Hitogami se relève avec " + std::to_string(boss.getHp()) + "/" + std::to_string(boss.getMaxHp()) + " PV."
                },
                false
            );
        }
    }


    bool hasAllInvitationsBeforeFireFlight(const Player& player)
    {
        for (int id = 1; id <= BossCatalog::getMaximumBossId(); ++id)
        {
            if (id == 27)
            {
                continue;
            }

            if (!player.isBossDefeated(id))
            {
                return false;
            }
        }

        return true;
    }

    void displayFireFlightLockedGate()
    {
        MessageScreen::show(
            "SEUIL DE FIREFLIGHT",
            "boss.fireflight.locked_gate",
            {
                "L'entrée de FireFlight apparaît dans le registre.",
                "Mais la porte ne s'ouvre pas.",
                "Une phrase est gravée dans l'air :",
                "Prouve ta valeur devant chaque variation majeure. Rassemble toutes les invitations.",
                "FireFlight n'est pas une rencontre de passage.",
                "C'est le dernier test du jeu actuel."
            },
            false
        );
    }

    void displayFireFlightFirstEntrance(const Player& player)
    {
        MessageScreen::show(
            "ENTRÉE DU CRÉATEUR",
            "boss.fireflight.first_entrance",
            {
                "Le registre cesse de faire semblant d'être neutre.",
                "Toutes les lettres récoltées brûlent en même temps dans ton inventaire.",
                "Une silhouette attend au centre d'une arène qui ressemble à un menu cassé.",
                "FireFlight te regarde, puis regarde au-dessus de toi, comme s'il voyait le code du monde.",
                "Tu as battu assez de règles pour mériter d'en rencontrer une vraie.",
                "Bienvenue dans le test final, " + player.getName() + "."
            },
            false
        );
        displayFireFlightSpecialCharacterDialogue(player);
    }


    bool askBossFightConfirmation(const BossPowerAnalysis& analysis)
    {
        MenuScreen screen("CONFIRMATION BOSS", "boss.confirmation");

        if (analysis.risk == BossPowerRisk::MajorDanger
            || analysis.risk == BossPowerRisk::ProbableExtermination)
        {
            screen.addLine("Procéder malgré tout ?");
            screen.addLine("Le registre a déjà senti que cette arène pouvait devenir une tombe.");
        }
        else
        {
            screen.addLine("Procéder au combat ?");
        }

        screen.addOption(1, "Entrer dans l'arène", "Le tour sera lancé après cette confirmation.", true, "boss.confirm.enter");
        screen.addOption(0, "Reculer", "Refermer la faille pour l'instant.", true, "boss.confirm.back");

        int confirmation = TerminalInterface::askMenuChoiceFromOptions(screen, "Choix invalide.");
        return confirmation == 1;
    }

    MenuOptionItemData makeBossChoiceTypeItemData(
        const std::string& name,
        const std::string& detail,
        const std::string& actionType,
        bool coop
    )
    {
        MenuOptionItemData itemData;
        itemData.structured = true;
        itemData.kind = "boss";
        itemData.section = coop ? "Boss coop" : "Boss";
        itemData.actionType = actionType;
        itemData.name = name;
        itemData.detail = detail;
        itemData.status = coop ? "Compatible groupe" : "Registre personnel";
        itemData.owner = coop ? "Groupe" : "Joueur";
        itemData.important = true;
        return itemData;
    }

    MenuScreen buildBossChoiceTypeScreen(const std::string& playerName, bool coop)
    {
        MenuScreen screen(coop ? "BOSS COOP" : "REGISTRE DES BOSS", coop ? "boss.coop.choice_type" : "boss.choice_type");
        screen.addSubtitle(playerName + ", choisis le type d'apparition du boss");

        if (coop)
        {
            screen.addLine("Le boss choisi doit être compatible avec tout le groupe.");
            screen.addOption(
                1,
                "Boss aléatoire compatible",
                "Le registre choisit parmi les boss débloqués par tous.",
                true,
                "boss.choice.random.coop",
                makeBossChoiceTypeItemData("Boss aléatoire compatible", "Le registre choisit parmi les boss débloqués par tous.", "select", true)
            );
            screen.addOption(
                2,
                "Choisir le boss",
                "Afficher les entités accessibles au groupe.",
                true,
                "boss.choice.manual.coop",
                makeBossChoiceTypeItemData("Choisir le boss", "Afficher les entités accessibles au groupe.", "select", true)
            );
        }
        else
        {
            screen.addOption(
                1,
                "Boss aléatoire",
                "Le registre choisit une entité disponible.",
                true,
                "boss.choice.random",
                makeBossChoiceTypeItemData("Boss aléatoire", "Le registre choisit une entité disponible.", "select", false)
            );
            screen.addOption(
                2,
                "Choisir le boss",
                "Afficher les entités que tu peux stabiliser.",
                true,
                "boss.choice.manual",
                makeBossChoiceTypeItemData("Choisir le boss", "Afficher les entités que tu peux stabiliser.", "select", false)
            );
        }

        screen.addBackOption("Retour", coop ? "boss.coop.choice.back" : "boss.choice.back");
        return screen;
    }

    int askBossChoiceType(const std::string& playerName, bool coop)
    {
        return TerminalInterface::askMenuChoiceFromOptions(
            buildBossChoiceTypeScreen(playerName, coop),
            "Veuillez entrer 0, 1 ou 2."
        );
    }

    constexpr std::size_t BOSS_SELECTION_PAGE_SIZE = 8;

    bool idInList(const std::vector<int>& ids, int bossId)
    {
        return std::find(ids.begin(), ids.end(), bossId) != ids.end();
    }

    std::string bossSelectionDisplayName(int bossId, const std::vector<int>& defeatedBossIds)
    {
        std::string name = BossCatalog::getRegistryDisplayName(bossId);

        if (idInList(defeatedBossIds, bossId))
        {
            Boss knownBoss = BossCatalog::createBoss(bossId);
            knownBoss.revealIdentity();
            name = knownBoss.getName() + " [Battu]";
        }

        return name + " " + BossCatalog::getRecommendedLevelText(bossId);
    }

    MenuOptionItemData makeBossSelectionItemData(
        int bossId,
        bool enabled,
        bool coop,
        const std::string& hint,
        const std::vector<int>& defeatedBossIds,
        const std::string& discoveryLocation
    )
    {
        MenuOptionItemData itemData;
        itemData.structured = true;
        itemData.kind = "boss";
        const bool identityKnown = idInList(defeatedBossIds, bossId)
            || BossCatalog::getRegistryDisplayName(bossId) != "???";
        itemData.section = idInList(defeatedBossIds, bossId)
            ? "Boss vaincus"
            : (identityKnown ? "Boss identifiés" : "Entités détectées");
        itemData.actionType = "select";
        itemData.name = bossSelectionDisplayName(bossId, defeatedBossIds);
        itemData.detail = hint;
        itemData.status = idInList(defeatedBossIds, bossId)
            ? "Déjà battu"
            : (enabled
                ? (identityKnown
                    ? (coop ? "Boss identifié — accessible au groupe" : "Boss identifié — accessible")
                    : (coop ? "Emplacement détecté — identité inconnue" : "Emplacement détecté — identité inconnue"))
                : (coop ? "Bloqué par le groupe" : "Trace encore instable"));
        itemData.progress = "Danger estimé : niveau conseillé "
            + std::to_string(BossCatalog::getRecommendedLevel(bossId));
        if (!discoveryLocation.empty())
        {
            itemData.progress += " | Emplacement approximatif : " + discoveryLocation;
        }
        itemData.owner = coop ? "Registre commun" : "Registre personnel";
        itemData.important = enabled;
        return itemData;
    }

    MenuScreen buildBossSelectionScreen(
        const std::vector<int>& visibleBossIds,
        const std::vector<int>& enabledBossIds,
        const std::vector<int>& defeatedBossIds,
        const Player& registryOwner,
        bool coop,
        std::size_t pageIndex
    )
    {
        MenuScreen screen(coop ? "SÉLECTION DU BOSS COOP" : "SÉLECTION DU BOSS", coop ? "boss.coop.selection" : "boss.selection");
        screen.addLine(coop
            ? "Sélectionne l'entité que le groupe veut affronter."
            : "Sélectionne l'entité que tu veux exterminer.");
        screen.addLine("Les niveaux affichés sont recommandés, pas bloquants : tenter avant ce niveau reste à tes risques et périls.");
        screen.addLine("Le registre n'affiche que les entités déjà détectées pour ce personnage.");
        screen.addLine("Le niveau conseillé est une estimation de danger, pas une connaissance complète de l'entité.");

        const std::size_t totalPages = PagedMenu::pageCount(visibleBossIds.size(), BOSS_SELECTION_PAGE_SIZE);
        const std::size_t safePageIndex = std::min(pageIndex, totalPages - 1);
        const std::size_t start = PagedMenu::firstIndex(safePageIndex, BOSS_SELECTION_PAGE_SIZE);
        const std::size_t end = PagedMenu::lastIndexExclusive(visibleBossIds.size(), safePageIndex, BOSS_SELECTION_PAGE_SIZE);

        screen.setPagination(safePageIndex, totalPages);
        screen.addSubtitle(PagedMenu::pageInfoText(safePageIndex, totalPages, visibleBossIds.size()));

        for (std::size_t index = start; index < end; ++index)
        {
            const int id = visibleBossIds[index];
            const bool enabled = std::find(enabledBossIds.begin(), enabledBossIds.end(), id) != enabledBossIds.end();
            const bool alreadyDefeated = idInList(defeatedBossIds, id);
            const std::string discoveryLocation = registryOwner.getBossDiscoveryLocation(id);
            std::string baseHint = BossCatalog::getRegistryHint(id);
            if (alreadyDefeated)
            {
                Boss knownBoss = BossCatalog::createBoss(id);
                knownBoss.revealIdentity();
                baseHint = knownBoss.getType() + " — Entité déjà identifiée et vaincue.";
            }
            std::string hint = baseHint
                + " Danger estimé : niveau conseillé " + std::to_string(BossCatalog::getRecommendedLevel(id))
                + " (non bloquant).";
            if (!discoveryLocation.empty())
            {
                hint += " Emplacement approximatif mémorisé : " + discoveryLocation + ".";
            }
            if (!enabled)
            {
                hint += coop
                    ? " L'un des registres du groupe bloque encore cette faille."
                    : " Cette faille est encore verrouillée ou trop instable.";
            }

            screen.addOption(
                id,
                bossSelectionDisplayName(id, defeatedBossIds),
                hint,
                enabled,
                coop ? "boss.coop.select." + std::to_string(id) : "boss.select." + std::to_string(id),
                makeBossSelectionItemData(id, enabled, coop, hint, defeatedBossIds, discoveryLocation)
            );
        }

        screen.addOption(0, "Retour", "Refermer le registre.", true, "boss.selection.back");

        if (safePageIndex > 0)
        {
            screen.addOption(98, "Page précédente", "Revoir les boss précédents.", true, "boss.selection.previous_page");
        }
        if (safePageIndex + 1 < totalPages)
        {
            screen.addOption(99, "Page suivante", "Voir les boss suivants.", true, "boss.selection.next_page");
        }

        screen.addFooterLine("Les boss vaincus récemment sont temporairement instables.");
        screen.addFooterLine("Leurs statistiques exactes restent inconnues avant l'arène.");

        return screen;
    }

    int askBossSelectionChoice(
        const std::vector<int>& visibleBossIds,
        const std::vector<int>& enabledBossIds,
        const std::vector<int>& defeatedBossIds,
        const Player& registryOwner,
        bool coop
    )
    {
        std::size_t pageIndex = 0;

        while (true)
        {
            Console::clear();
            MenuScreen screen = buildBossSelectionScreen(visibleBossIds, enabledBossIds, defeatedBossIds, registryOwner, coop, pageIndex);
            const int choice = TerminalInterface::askMenuChoiceFromOptions(
                screen,
                "Veuillez entrer un identifiant de boss affiché."
            );

            if (choice == 98 && pageIndex > 0)
            {
                --pageIndex;
                continue;
            }

            const std::size_t totalPages = PagedMenu::pageCount(visibleBossIds.size(), BOSS_SELECTION_PAGE_SIZE);
            if (choice == 99 && pageIndex + 1 < totalPages)
            {
                ++pageIndex;
                continue;
            }

            return choice;
        }
    }


}

// EN: ProceduralChallengeAndQuestSystem.cpp implements procedural reflection/exploration puzzles with anti-repeat memory and procedural city contracts.
// FR: ProceduralChallengeAndQuestSystem.cpp implémente des épreuves procédurales de réflexion/exploration avec mémoire anti-répétition et des contrats procéduraux par ville.

#include "quest/ProceduralChallengeAndQuestSystem.hpp"

#include "core/CanonicalJournalUtils.hpp"
#include "core/Console.hpp"
#include "core/Random.hpp"
#include "economy/Money.hpp"
#include "economy/shop/DynamicGearAndBlueprintSystem.hpp"
#include "entity/Player.hpp"
#include "interface/TerminalInterface.hpp"
#include "interface/menu/common/MessageScreen.hpp"
#include "interface/model/MenuScreen.hpp"
#include "progression/ActionMasterySystem.hpp"
#include "world/City.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <deque>
#include <string>
#include <vector>

namespace
{
    using CanonicalJournalUtils::recordCount;
    using CanonicalJournalUtils::stableHash;

    std::deque<std::string> gRecentChallengeSignatures;

    void shuffleChallengeOptions(ProceduralReflectionChallenge& ch, Random& random)
    {
        std::vector<std::size_t> order(ch.options.size());
        for (std::size_t i = 0; i < order.size(); ++i) order[i] = i;
        for (std::size_t i = order.size(); i > 1; --i)
        {
            const std::size_t j = static_cast<std::size_t>(random.between(0, static_cast<int>(i - 1)));
            std::swap(order[i - 1], order[j]);
        }
        std::vector<std::string> shuffled;
        shuffled.reserve(order.size());
        int newCorrect = 1;
        for (std::size_t pos = 0; pos < order.size(); ++pos)
        {
            shuffled.push_back(ch.options[order[pos]]);
            if (static_cast<int>(order[pos] + 1) == ch.correctChoice)
            {
                newCorrect = static_cast<int>(pos + 1);
            }
        }
        ch.options = std::move(shuffled);
        ch.correctChoice = newCorrect;
    }

    ProceduralReflectionChallenge buildProceduralCandidate(int family, Random& random, const std::string& contextTag)
    {
        ProceduralReflectionChallenge ch;
        switch (family % 8)
        {
            case 0:
            {
                // Calcul marchand PC/remise
                const int qty = random.between(3, 9);
                const int unit = random.between(6, 18);
                const int discount = random.between(2, 9);
                const int ans = qty * unit - discount;
                ch.signature = "proc_trade_" + std::to_string(qty) + "_" + std::to_string(unit) + "_" + std::to_string(discount);
                ch.category = "Calcul marchand & vigilance";
                ch.title = "COMPTE DE COMPTOIR";
                ch.question = "Un marchand te propose " + std::to_string(qty) + " lots à " + std::to_string(unit)
                    + " PC pièce, avec une remise globale de " + std::to_string(discount) + " PC. Combien dois-tu payer exactement ?";
                ch.options = {
                    std::to_string(ans) + " PC",
                    std::to_string(ans + discount) + " PC",
                    std::to_string(std::max(1, ans - unit)) + " PC"
                };
                ch.correctChoice = 1;
                ch.successLine = "Compte juste ! Personne ne te glisse d'erreur sur l'ardoise.";
                ch.failureLine = "Tu recomptes trop vite et perds un peu de temps à vérifier la bourse.";
                break;
            }
            case 1:
            {
                // Ravitaillement & expédition
                const int days = random.between(3, 8);
                const int members = random.between(2, 5);
                const int perDay = random.between(1, 2);
                const int ans = days * members * perDay;
                ch.signature = "proc_ration_" + std::to_string(days) + "_" + std::to_string(members) + "_" + std::to_string(perDay);
                ch.category = "Logistique d'expédition";
                ch.title = "CALCUL DES RATIONS";
                ch.question = "Une sortie dure " + std::to_string(days) + " jours pour " + std::to_string(members)
                    + " voyageurs consommant chacun " + std::to_string(perDay) + " ration(s) par jour. Combien de rations faut-il au minimum ?";
                ch.options = {
                    std::to_string(ans) + " rations",
                    std::to_string(ans + members) + " rations",
                    std::to_string(std::max(1, ans - days)) + " rations"
                };
                ch.correctChoice = 1;
                ch.successLine = "Ravitaillement calibré au plus juste : ni surcharge ni pénurie.";
                ch.failureLine = "Le calcul approximatif alourdit un peu la préparation du départ.";
                break;
            }
            case 2:
            {
                // Orientation boussole / soleil
                struct CompassCase { const char* id; const char* q; const char* ok; const char* w1; const char* w2; };
                static const std::array<CompassCase, 6> cases = {{
                    {"dawn_n", "À l'aube, le soleil se lève à l'Est. Si tu marches face au Nord, où se trouve le soleil ?", "À ta droite", "À ta gauche", "Derrière toi"},
                    {"dawn_s", "À l'aube, le soleil se lève à l'Est. Si tu marches face au Sud, où se trouve le soleil ?", "À ta gauche", "À ta droite", "Devant toi"},
                    {"dusk_n", "Au crépuscule, le soleil se couche à l'Ouest. Face au Nord, où se trouve le soleil ?", "À ta gauche", "À ta droite", "Devant toi"},
                    {"dusk_s", "Au crépuscule, le soleil se couche à l'Ouest. Face au Sud, où se trouve le soleil ?", "À ta droite", "À ta gauche", "Derrière toi"},
                    {"wind_e", "Un vent froid souffle plein Nord vers le Sud. Si tu marches vers l'Est, d'où te frappe le vent ?", "De ta gauche", "De ta droite", "De face"},
                    {"moss_n", "Sur une route inconnue, tu repères l'Est à ta droite. Vers quel point cardinal avances-tu ?", "Le Nord", "Le Sud", "L'Ouest"}
                }};
                const auto& c = cases[static_cast<std::size_t>(random.between(0, static_cast<int>(cases.size()) - 1))];
                ch.signature = std::string("proc_compass_") + c.id;
                ch.category = "Orientation & repérage";
                ch.title = "CAP SUR LE TERRAIN";
                ch.question = c.q;
                ch.options = {c.ok, c.w1, c.w2};
                ch.correctChoice = 1;
                ch.successLine = "Tu gardes le bon cap sans dévier de la piste.";
                ch.failureLine = "Tu hésites à la bifurcation et fais un petit détour inutile.";
                break;
            }
            case 3:
            {
                // Encombrement & capacité
                const int weightPerCrate = random.between(4, 9);
                const int fullCrates = random.between(3, 8);
                const int remainder = random.between(1, weightPerCrate - 1);
                const int capacity = fullCrates * weightPerCrate + remainder;
                ch.signature = "proc_load_" + std::to_string(capacity) + "_" + std::to_string(weightPerCrate);
                ch.category = "Charge & transport";
                ch.title = "LIMITE DE PORTAGE";
                ch.question = "Il te reste exactement " + std::to_string(capacity) + " unités de charge libres dans ton sac. "
                    + "Chaque caisse pèse " + std::to_string(weightPerCrate) + " unités. Combien de caisses entières peux-tu porter sans dépasser la limite ?";
                ch.options = {
                    std::to_string(fullCrates) + " caisses",
                    std::to_string(fullCrates + 1) + " caisses",
                    std::to_string(std::max(1, fullCrates - 1)) + " caisses"
                };
                ch.correctChoice = 1;
                ch.successLine = "Chargement équilibré : tu évites la surcharge en pleine marche.";
                ch.failureLine = "Les sangles tirent plus que prévu : tu dois réajuster ton sac en route.";
                break;
            }
            case 4:
            {
                // Dosage alchimie / atelier
                const int herbsPerVial = random.between(2, 6);
                const int vials = random.between(3, 8);
                const int ans = herbsPerVial * vials;
                ch.signature = "proc_alch_" + std::to_string(herbsPerVial) + "_" + std::to_string(vials);
                ch.category = "Dosage & savoir d'atelier";
                ch.title = "PROPORTION D'ATELIER";
                ch.question = "Une préparation stable demande " + std::to_string(herbsPerVial) + " mesures d'herbes par fiole. "
                    + "Combien de mesures faut-il réunir pour préparer " + std::to_string(vials) + " fioles propres ?";
                ch.options = {
                    std::to_string(ans) + " mesures",
                    std::to_string(ans + herbsPerVial) + " mesures",
                    std::to_string(herbsPerVial + vials) + " mesures"
                };
                ch.correctChoice = 1;
                ch.successLine = "Dosage impeccable : aucun réactif gâché.";
                ch.failureLine = "Erreur de mesure : tu perds un peu de temps à corriger le mélange.";
                break;
            }
            case 5:
            {
                // Échéance de contrat de guilde
                const int today = random.between(4, 24);
                const int duration = random.between(3, 9);
                const int deadline = today + duration;
                ch.signature = "proc_deadline_" + std::to_string(today) + "_" + std::to_string(duration);
                ch.category = "Gestion de contrat";
                ch.title = "ÉCHÉANCE DE GUILDE";
                ch.question = "Nous sommes au jour " + std::to_string(today) + " et un client impose un délai strict de "
                    + std::to_string(duration) + " jours. Quel est le dernier jour pour rendre la mission dans les temps ?";
                ch.options = {
                    "Jour " + std::to_string(deadline),
                    "Jour " + std::to_string(deadline + 2),
                    "Jour " + std::to_string(std::max(1, deadline - 2))
                };
                ch.correctChoice = 1;
                ch.successLine = "Planning clair : tu ne risques pas de rater l'échéance.";
                ch.failureLine = "Tu confonds les dates et dois revérifier ton carnet.";
                break;
            }
            case 6:
            {
                // Ronde de garde / intervalle horaire
                const int startH = random.between(1, 14);
                const int stepH = random.between(2, 4);
                const int patrols = random.between(2, 3);
                const int ans = startH + stepH * patrols;
                ch.signature = "proc_patrol_" + std::to_string(startH) + "_" + std::to_string(stepH) + "_" + std::to_string(patrols);
                ch.category = "Observation & rythme";
                ch.title = "RYTHME DES RONDES";
                ch.question = "Une patrouille passe toutes les " + std::to_string(stepH) + " heures. Elle vient de passer à "
                    + std::to_string(startH) + "h. À quelle heure aura lieu le " + std::to_string(patrols) + "e passage suivant ?";
                ch.options = {
                    std::to_string(ans) + "h",
                    std::to_string(ans + stepH) + "h",
                    std::to_string(std::max(1, ans - 1)) + "h"
                };
                ch.correctChoice = 1;
                ch.successLine = "Tu cales ton déplacement pile dans la fenêtre calme.";
                ch.failureLine = "Ton estimation est décalée et te force à patienter à couvert.";
                break;
            }
            default:
            {
                // Déduction de traces & prudence de terrain
                struct FieldCase { const char* id; const char* q; const char* ok; const char* w1; const char* w2; };
                static const std::array<FieldCase, 6> cases = {{
                    {"tracks_wet", "Des empreintes profondes dans la boue ont leurs bords encore nets et humides. Qu'en déduis-tu ?", "Le passage est très récent : redoubler de vigilance.", "Les traces datent d'au moins trois semaines.", "Un oiseau léger est passé par là."},
                    {"bridge_creak", "Un pont suspendu a deux planches pourries et une corde effilochée au milieu. Quel est le réflexe le plus sûr ?", "Tester les appuis, alléger la traversée ou chercher un gué.", "Traverser au sprint sans regarder.", "Couper l'autre corde pour équilibrer."},
                    {"smoke_camp", "Une fine fumée blanche monte d'un bois calme alors qu'aucun village n'est sur la carte. Que fais-tu ?", "Observer à distance contre le vent avant de te montrer.", "Crier ton nom pour te faire connaître.", "Allumer un second feu encore plus grand."},
                    {"water_clear", "Près d'un marais, une mare immobile n'a ni insectes ni plantes sur ses bords. Que suspectes-tu ?", "Une eau probablement contaminée ou acide : ne pas y toucher.", "La meilleure eau potable de la région.", "Un signe certain de trésor au fond."},
                    {"echo_cave", "Dans une galerie souterraine, un courant d'air frais souffle depuis un boyau étroit. Qu'indique-t-il ?", "Une probable issue ou cheminée d'aération reliée à l'extérieur.", "Un mur totalement hermétique devant toi.", "Que le plafond va fondre immédiatement."},
                    {"seal_wax", "Tu reçois une lettre officielle dont le sceau de cire est fendu proprement sur le côté puis recollé. Que notes-tu ?", "Le pli a probablement déjà été ouvert et lu en route.", "La cire a grandi toute seule avec le froid.", "C'est une marque obligatoire de la guilde."}
                }};
                const auto& c = cases[static_cast<std::size_t>(random.between(0, static_cast<int>(cases.size()) - 1))];
                ch.signature = std::string("proc_field_") + c.id + "_" + contextTag;
                ch.category = "Déduction & exploration";
                ch.title = "LECTURE DE TERRAIN";
                ch.question = c.q;
                ch.options = {c.ok, c.w1, c.w2};
                ch.correctChoice = 1;
                ch.successLine = "Excellente lecture de terrain : tu gardes une longueur d'avance.";
                ch.failureLine = "Tu sous-estimes l'indice et perds l'initiative sur cette portion.";
                break;
            }
        }
        shuffleChallengeOptions(ch, random);
        return ch;
    }
}

bool ProceduralChallengeAndQuestSystem::wasRecentlyAnswered(const std::string& signature)
{
    return std::find(gRecentChallengeSignatures.begin(), gRecentChallengeSignatures.end(), signature)
        != gRecentChallengeSignatures.end();
}

void ProceduralChallengeAndQuestSystem::recordAnsweredChallengeSignature(const std::string& signature)
{
    if (signature.empty()) return;
    if (wasRecentlyAnswered(signature)) return;
    gRecentChallengeSignatures.push_back(signature);
    while (gRecentChallengeSignatures.size() > AntiRepeatWindowSize)
    {
        gRecentChallengeSignatures.pop_front();
    }
}

void ProceduralChallengeAndQuestSystem::clearSessionHistoryForTests()
{
    gRecentChallengeSignatures.clear();
}

ProceduralReflectionChallenge ProceduralChallengeAndQuestSystem::generateReflectionChallenge(
    const Player& player,
    const std::string& contextTag,
    Random& random
)
{
    (void)player;
    ProceduralReflectionChallenge chosen;
    for (int attempt = 0; attempt < 24; ++attempt)
    {
        const int family = random.between(0, 7);
        ProceduralReflectionChallenge candidate = buildProceduralCandidate(family, random, contextTag);
        if (!wasRecentlyAnswered(candidate.signature))
        {
            chosen = std::move(candidate);
            break;
        }
        if (attempt == 23)
        {
            chosen = std::move(candidate);
        }
    }
    return chosen;
}

int ProceduralChallengeAndQuestSystem::contractsDoneToday(const Player& player)
{
    const std::string dayKey = "day_" + std::to_string(player.getWorldDaysElapsed());
    return recordCount(player, "contrats_proceduraux_jour", dayKey);
}

bool ProceduralChallengeAndQuestSystem::isContractAlreadyDoneToday(const Player& player, const std::string& contractId)
{
    return recordCount(player, "contrats_proceduraux_ids", contractId) > 0;
}

std::vector<ProceduralCityContract> ProceduralChallengeAndQuestSystem::dailyContractsForCity(
    const Player& player,
    const std::string& cityId
)
{
    const int day = player.getWorldDaysElapsed();
    const int lv = std::max(1, player.getLevel());
    const int tier = DynamicGearAndBlueprintSystem::tierForPlayerLevel(lv);
    const std::string roman = DynamicGearAndBlueprintSystem::tierRomanLabel(tier);
    const City* city = City::findById(cityId);
    const std::string cityName = (city != nullptr) ? city->getName() : cityId;

    static const std::array<const char*, 8> clients = {
        "Intendant de la porte", "Marchande de tissus", "Maître de relais",
        "Guetteur de rempart", "Herboriste de place", "Archiviste adjoint",
        "Chef de caravane", "Meunier du faubourg"
    };
    struct ArchetypeDef
    {
        const char* archetype;
        const char* titlePrefix;
        const char* briefingTemplate;
        int copperFactor;
        int xpFactor;
    };
    static const std::array<ArchetypeDef, 6> archetypes = {{
        {"Inspection", "Vérifier la borne de ", "Contrôler l'état des balises et signaler les dégâts autour de ", 100, 100},
        {"Escorte", "Accompagner un chariot près de ", "Sécuriser un trajet court et gérer un imprévu logistique aux abords de ", 115, 110},
        {"Enquête", "Éclaircir des traces autour de ", "Recouper des témoignages locaux et identifier une piste crédible près de ", 105, 120},
        {"Collecte", "Relever des échantillons hors de ", "Repérer et prélever proprement des ressources de terrain autour de ", 95, 105},
        {"Patrouille", "Ronde de vigilance sur ", "Surveiller un secteur calme mais sensible aux portes de ", 110, 115},
        {"Livraison", "Courrier urgent dans ", "Acheminer un pli scellé en respectant le délai et le trajet sûr dans ", 100, 95}
    }};

    struct RegionalRequestDef
    {
        const char* archetype;
        const char* client;
        const char* title;
        const char* briefing;
        int copperFactor;
        int xpFactor;
    };

    auto regionalRequestsFor = [&](const std::string& cid) -> std::vector<RegionalRequestDef> {
        if (cid == "karak_nain")
        {
            return {
                {"Régional / Forge", "Maître-forgeron de Karak", "Stabiliser un fourneau runique profond", "Vérifier les conduits thermiques des forges souterraines de Karak-Sous-Pierre.", 122, 115},
                {"Régional / Galerie", "Contremaître des rails", "Sécuriser la galerie de fer-froid", "Inspecter les étais et baliser une veine instable sous la montagne.", 118, 122}
            };
        }
        if (cid == "fleche_lymerie")
        {
            return {
                {"Régional / Canopée", "Gardienne de la Flèche", "Pister des braconniers sous la canopée", "Relever des pièges illégaux et protéger les sentiers suspendus de Lymerie.", 120, 124},
                {"Régional / Sylvain", "Herboriste de Lymerie", "Récolter une sève lumineuse rare", "Prélever proprement une résine fragile sans abîmer l'arbre-mère.", 116, 118}
            };
        }
        if (cid == "lys_de_givre")
        {
            return {
                {"Régional / Boréal", "Garde boréal du Nord", "Baliser le col des vents blancs", "Replacer les fanions d'orientation avant qu'une tempête ne coupe le passage.", 124, 120},
                {"Régional / Sanctuaire", "Soigneuse du Lys", "Relever une fissure de givre ancien", "Mesurer la progression du froid près des arches gelées.", 118, 125}
            };
        }
        if (cid == "oasis_protecteur")
        {
            return {
                {"Régional / Caravane", "Guide des dunes", "Sécuriser un convoi d'eau pure", "Escorter un ravitaillement vital entre les puits extérieurs d'Oasis.", 125, 118},
                {"Régional / Alchimie", "Apothicaire solaire", "Filtrer le sel d'une source chaude", "Prélever des cristaux thermiques pour les élixirs de l'Oasis.", 120, 122}
            };
        }
        if (cid == "port_lanterne")
        {
            return {
                {"Régional / Quais", "Capitaine des lanternes", "Contrôler les amarres de marée basse", "Surveiller les débarquements nocturnes et éviter un sabotage de quai.", 122, 116},
                {"Régional / Route salée", "Négociante du port", "Auditer une cargaison suspecte", "Démêler un manifeste de cargaison trafiqué sous les arches.", 124, 120}
            };
        }
        if (cid == "rocheveille")
        {
            return {
                {"Régional / Mine", "Chef des puits de Rocheveille", "Inspecter les treuils d'extraction", "Prévenir une rupture de câble avant la relève des mineurs.", 118, 118},
                {"Régional / Filon", "Prospecteur local", "Cartographier un couloir effondré", "Repérer un contournement sûr pour récupérer des éclats de fer runique.", 122, 120}
            };
        }
        if (cid == "bastion_pyrite")
        {
            return {
                {"Régional / Cratère", "Veilleur de Pyrite", "Surveiller une coulée de cendre", "Signaler les poches de gaz sulfureux autour de l'Avant-poste de Pyrite.", 126, 124},
                {"Régional / Basalte", "Artificier du bastion", "Récupérer un noyau de pyrite tiède", "Extraire un fragment stable sans déclencher de combustion.", 124, 120}
            };
        }
        if (cid == "umbra_noctis")
        {
            return {
                {"Régional / Ombres", "Veilleur des toits", "Vérifier un relais de lanternes sourdes", "Parcourir les corniches d'Umbra Noctis sans éveiller les patrouilles.", 124, 124},
                {"Régional / Ruelles", "Archiviste nocturne", "Recouper une rumeur d'effraction", "Identifier qui a déplacé un sceau dans les passages bas.", 120, 122}
            };
        }
        if (cid == "palentopia")
        {
            return {
                {"Régional / Dôme", "Érudit du Dôme", "Calibrer un prisme de protection", "Ajuster les lentilles de mana aux abords de Palentopia.", 126, 126},
                {"Régional / Reliques", "Conservateur arcanique", "Escorter une caisse de grimoires", "Protéger un transfert d'ouvrages rares entre deux ailes du Dôme.", 122, 122}
            };
        }
        return {
            {"Régional / Brume", "Patrouilleur de Valebrume", "Surveiller la lisière de brume", "Contrôler les lanternes de bordure autour de la forêt ancienne.", 116, 118},
            {"Régional / Village", "Intendant des murs", "Collecter résine et pieux de renfort", "Rassembler de quoi consolider les palissades extérieures de Valebrume.", 114, 116}
        };
    };

    // Rewards scale smoothly across all 10 D&D-aligned tiers (no premature cap!).
    const int baseCopper = 55 + tier * 95 + lv * 10;
    const int baseXp = 36 + tier * 48 + lv * 6;

    std::vector<ProceduralCityContract> result;
    result.reserve(4);

    // 2 local/regional specialty requests unique to the current city + 2 rotating general guild requests.
    const std::vector<RegionalRequestDef> regList = regionalRequestsFor(cityId);
    for (std::size_t r = 0; r < regList.size() && result.size() < 2; ++r)
    {
        const RegionalRequestDef& req = regList[r];
        ProceduralCityContract c;
        c.id = "pc_reg_" + cityId + "_d" + std::to_string(day) + "_" + std::to_string(r);
        c.cityId = cityId;
        c.clientName = req.client;
        c.archetype = std::string(req.archetype) + " | Palier " + roman;
        c.title = req.title;
        c.briefing = req.briefing;
        c.recommendedLevel = std::max(1, lv);
        c.rewardCopper = std::max(40, baseCopper * req.copperFactor / 100);
        c.rewardXp = std::max(25, baseXp * req.xpFactor / 100);
        result.push_back(c);
    }

    for (int i = 0; i < 2; ++i)
    {
        const std::uint32_t h = stableHash(cityId + ":proc_contract:" + std::to_string(day) + ":" + std::to_string(i));
        const auto& arch = archetypes[h % archetypes.size()];
        const char* client = clients[(h / 7u) % clients.size()];

        ProceduralCityContract c;
        c.id = "pc_" + cityId + "_d" + std::to_string(day) + "_" + std::to_string(i);
        c.cityId = cityId;
        c.clientName = client;
        c.archetype = std::string(arch.archetype) + " | Palier " + roman;
        c.title = std::string(arch.titlePrefix) + cityName;
        c.briefing = std::string(arch.briefingTemplate) + cityName + ".";
        c.recommendedLevel = std::max(1, lv - 1 + (i % 3));
        c.rewardCopper = std::max(30, baseCopper * arch.copperFactor / 100);
        c.rewardXp = std::max(20, baseXp * arch.xpFactor / 100);
        result.push_back(c);
    }
    return result;
}

ProceduralContractResolution ProceduralChallengeAndQuestSystem::resolveContract(
    Player& player,
    const ProceduralCityContract& contract,
    bool trialSucceeded
)
{
    ProceduralContractResolution res;
    if (contractsDoneToday(player) >= MaxProceduralContractsPerDay)
    {
        res.lines.push_back("Tu as déjà rempli tes " + std::to_string(MaxProceduralContractsPerDay) + " contrats procéduraux aujourd'hui. Reviens demain.");
        return res;
    }
    if (isContractAlreadyDoneToday(player, contract.id))
    {
        res.lines.push_back("Ce contrat du jour a déjà été honoré.");
        return res;
    }

    const int copper = trialSucceeded ? (contract.rewardCopper * 120 / 100) : (contract.rewardCopper * 80 / 100);
    const int xp = trialSucceeded ? (contract.rewardXp * 120 / 100) : (contract.rewardXp * 85 / 100);

    // Record daily counter BEFORE advancing time so day rollover never resets today's quota or skips Lunar nights!
    const std::string dayKey = "day_" + std::to_string(player.getWorldDaysElapsed());
    player.recordCanonicalEvent("contrats_proceduraux_jour", dayKey, contract.id, 1);
    player.recordCanonicalEvent("contrats_proceduraux_ids", contract.id, contract.title, 1);
    player.recordCanonicalEvent("contrats_proceduraux_total", "done", contract.archetype, 1);
    if (contract.archetype.find("Régional") != std::string::npos)
    {
        player.recordCanonicalEvent("contrats_regionaux_reussis", contract.id, contract.title, 1);
    }

    player.getInventory().earnCopper(copper);
    player.gainExperience(xp);
    if (player.getWorldDayProgressUnits() < 4)
    {
        player.advanceWorldDayUnits(1);
    }
    if (trialSucceeded)
    {
        ActionMasterySystem::recordPractice(player, ActionMasteryKind::DetailObservation, 1);
    }

    res.completed = true;
    res.bonusEarned = trialSucceeded;
    res.copperReward = copper;
    res.xpReward = xp;
    res.lines.push_back(
        trialSucceeded
            ? (contract.clientName + " salue ton sens de l'observation et ajoute une prime d'efficacité (+20 %).")
            : (contract.clientName + " valide le contrat malgré un petit contretemps en chemin.")
    );
    res.lines.push_back("Récompenses : +" + Money::formatCopper(copper) + " | +" + std::to_string(xp) + " XP.");
    return res;
}

void ProceduralChallengeAndQuestSystem::openProceduralContractsMenu(Player& player, const std::string& cityId, Random& random)
{
    const City* city = City::findById(cityId);
    const std::string cityName = (city != nullptr) ? city->getName() : cityId;

    while (true)
    {
        const int doneToday = contractsDoneToday(player);
        const int remaining = std::max(0, MaxProceduralContractsPerDay - doneToday);
        const std::vector<ProceduralCityContract> contracts = dailyContractsForCity(player, cityId);

        MenuScreen screen("CONTRATS PROCÉDURAUX — " + cityName, "quest.procedural_contracts.menu");
        screen.addSubtitle(
            "Renouvelés chaque jour selon ta ville et ton niveau | Restants aujourd'hui : "
            + std::to_string(remaining) + "/" + std::to_string(MaxProceduralContractsPerDay)
        );
        screen.addLine("Chaque contrat inclut une épreuve de réflexion ou d'exploration générée à la volée (avec mémoire anti-répétition).");
        screen.addBackOption("Retour à la ville", "quest.procedural_contracts.back");

        for (std::size_t i = 0; i < contracts.size(); ++i)
        {
            const ProceduralCityContract& c = contracts[i];
            const bool done = isContractAlreadyDoneToday(player, c.id);
            const bool canDo = !done && remaining > 0;
            screen.addOption(
                static_cast<int>(i + 1),
                "[" + c.archetype + "] " + c.title + (done ? " [Terminé]" : ""),
                done
                    ? "Déjà honoré aujourd'hui."
                    : (remaining <= 0
                        ? "Raison : limite de " + std::to_string(MaxProceduralContractsPerDay) + " contrats procéduraux par jour atteinte."
                        : (c.clientName + " — " + c.briefing + " | Prime ~" + Money::formatCopper(c.rewardCopper) + ", +" + std::to_string(c.rewardXp) + " XP.")),
                canDo,
                "quest.procedural_contracts.pick." + c.id
            );
        }

        const int pick = TerminalInterface::askMenuChoiceFromOptions(screen, "Choisis un contrat procédural.");
        Console::clear();
        if (pick == 0) return;
        if (pick < 1 || pick > static_cast<int>(contracts.size())) continue;

        const ProceduralCityContract& selected = contracts[static_cast<std::size_t>(pick - 1)];
        if (remaining <= 0 || isContractAlreadyDoneToday(player, selected.id)) continue;

        const ProceduralReflectionChallenge puzzle = generateReflectionChallenge(player, selected.cityId + "_" + selected.archetype, random);
        MenuScreen pScreen(puzzle.title + " — " + selected.title, "quest.procedural_contracts.trial");
        pScreen.addSubtitle("Catégorie : " + puzzle.category + " | Client : " + selected.clientName);
        pScreen.addLine(selected.briefing);
        pScreen.addLine(puzzle.question);
        for (std::size_t k = 0; k < puzzle.options.size(); ++k)
        {
            pScreen.addOption(static_cast<int>(k + 1), puzzle.options[k], "Choix " + std::to_string(k + 1), true, "quest.procedural_contracts.ans");
        }
        const int ans = TerminalInterface::askMenuChoiceFromOptions(pScreen, "Choisis une réponse.");
        Console::clear();

        recordAnsweredChallengeSignature(puzzle.signature);
        const bool ok = (ans == puzzle.correctChoice);
        const ProceduralContractResolution res = resolveContract(player, selected, ok);
        std::vector<std::string> out;
        out.push_back(ok ? puzzle.successLine : puzzle.failureLine);
        out.insert(out.end(), res.lines.begin(), res.lines.end());
        MessageScreen::show(
            ok ? "CONTRAT RÉUSSI AVEC BONUS" : "CONTRAT ACCOMPLI",
            "quest.procedural_contracts.result",
            out,
            false
        );
    }
}

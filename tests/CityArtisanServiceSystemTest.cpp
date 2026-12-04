// EN: Unit tests for CityArtisanServiceSystem: local quality impact across blacksmith, enchanter, alchemist, transport, and 10 regional specialties.
// FR: Tests unitaires de CityArtisanServiceSystem : impact réel de la qualité locale sur forgeron, enchanteur, alchimiste, transport et 10 spécialités régionales.

#include "character/RaceCatalog.hpp"
#include "class_system/ClassCatalog.hpp"
#include "entity/Player.hpp"
#include "world/City.hpp"
#include "world/CityArtisanServiceSystem.hpp"
#include "world/CityEconomyDynamicsSystem.hpp"
#include "world/CityTravelRules.hpp"

#include <cassert>
#include <iostream>
#include <string>
#include <vector>

int main()
{
    // 1. Blacksmith: Karak-Sous-Pierre / Rocheveille outperform Valebrume on quality, cap, cost and automaton maintenance.
    const BlacksmithServiceProfile karakForge = CityArtisanServiceSystem::blacksmithProfile("karak_nain", 10, 0, 0);
    const BlacksmithServiceProfile rocheForge = CityArtisanServiceSystem::blacksmithProfile("rocheveille", 10, 0, 0);
    const BlacksmithServiceProfile valebrumeForge = CityArtisanServiceSystem::blacksmithProfile("valebrume", 10, 0, 0);
    assert(karakForge.qualityScore > valebrumeForge.qualityScore);
    assert(rocheForge.qualityScore > valebrumeForge.qualityScore);
    assert(karakForge.repairCapPercent == 100);
    assert(karakForge.canPerformPrecisionCare);
    assert(karakForge.automatonDiscountPercent > valebrumeForge.automatonDiscountPercent);

    const int karakCostHuman = CityArtisanServiceSystem::computeBlacksmithRepairPrice(karakForge, 30, 100, 300, false, false);
    const int karakCostAuto = CityArtisanServiceSystem::computeBlacksmithRepairPrice(karakForge, 30, 100, 300, false, true);
    const int valebrumeCostHuman = CityArtisanServiceSystem::computeBlacksmithRepairPrice(valebrumeForge, 30, 100, 300, false, false);
    assert(karakCostHuman < valebrumeCostHuman);
    assert(karakCostAuto < karakCostHuman);

    // 2. Enchanter: Flèche de Lymerie / Palentopia / Lys-de-Givre reduce break/transfer/backlash risk vs Bastion Pyrite, while staying strictly bounded.
    const EnchanterServiceProfile lymerieEnch = CityArtisanServiceSystem::enchanterProfile("fleche_lymerie", 10, 0, 0);
    const EnchanterServiceProfile palentopiaEnch = CityArtisanServiceSystem::enchanterProfile("palentopia", 10, 0, 0);
    const EnchanterServiceProfile pyriteEnch = CityArtisanServiceSystem::enchanterProfile("bastion_pyrite", 10, 0, 0);
    assert(lymerieEnch.qualityScore > pyriteEnch.qualityScore);
    assert(palentopiaEnch.qualityScore > pyriteEnch.qualityScore);
    assert(lymerieEnch.breakRiskDeltaPercent < pyriteEnch.breakRiskDeltaPercent);
    assert(lymerieEnch.transferRiskDeltaPercent < pyriteEnch.transferRiskDeltaPercent);

    const int lymerieRisk = CityArtisanServiceSystem::adjustedEnchantmentRisk(25, lymerieEnch);
    const int pyriteRisk = CityArtisanServiceSystem::adjustedEnchantmentRisk(25, pyriteEnch);
    assert(lymerieRisk < pyriteRisk);
    assert(CityArtisanServiceSystem::adjustedEnchantmentRisk(1, lymerieEnch) >= 1);
    assert(CityArtisanServiceSystem::adjustedEnchantmentRisk(95, pyriteEnch) <= 95);

    // 3. Alchemist: Lys-de-Givre & Oasis du Protecteur beat Valebrume on potency and price, and all 10 cities have unique signatures & specialties.
    const AlchemistServiceProfile lysAlch = CityArtisanServiceSystem::alchemistProfile("lys_de_givre", 10, 0, 0);
    const AlchemistServiceProfile oasisAlch = CityArtisanServiceSystem::alchemistProfile("oasis_protecteur", 10, 0, 0);
    const AlchemistServiceProfile valebrumeAlch = CityArtisanServiceSystem::alchemistProfile("valebrume", 10, 0, 0);
    assert(lysAlch.qualityScore > valebrumeAlch.qualityScore);
    assert(oasisAlch.qualityScore > valebrumeAlch.qualityScore);
    assert(CityArtisanServiceSystem::adjustedAlchemistPower(40, lysAlch) > CityArtisanServiceSystem::adjustedAlchemistPower(40, valebrumeAlch));
    assert(CityArtisanServiceSystem::adjustedAlchemistPrice(80, oasisAlch, true) < CityArtisanServiceSystem::adjustedAlchemistPrice(80, oasisAlch, false));

    for (const City& city : City::getCatalog())
    {
        const AlchemistServiceProfile ap = CityArtisanServiceSystem::alchemistProfile(city.getId(), 10, 0, 0);
        const CityRegionalSpecialty spec = CityArtisanServiceSystem::regionalSpecialtyFor(city.getId());
        assert(!ap.signatureName.empty());
        assert(!ap.signatureIngredientId.empty());
        assert(spec.cityId == city.getId());
        assert(!spec.goodsName.empty());
        assert(!spec.description.empty());
        assert(!spec.tradeTip.empty());
    }

    // 4. Transport: Port-Lanterne beats Valebrume (bonus distance marks & lower preparation price).
    const TransportServiceProfile portTrans = CityArtisanServiceSystem::transportProfile("port_lanterne", 10, 0, 0);
    const TransportServiceProfile valebrumeTrans = CityArtisanServiceSystem::transportProfile("valebrume", 10, 0, 0);
    assert(portTrans.qualityScore > valebrumeTrans.qualityScore);
    assert(portTrans.bonusDistanceMarks == 1);
    assert(valebrumeTrans.bonusDistanceMarks == 0);
    assert(CityArtisanServiceSystem::adjustedTransportPrice(60, portTrans) < CityArtisanServiceSystem::adjustedTransportPrice(60, valebrumeTrans));

    // 5. Crisis / reconstruction degrades local workshop quality cleanly.
    const BlacksmithServiceProfile karakCrisis = CityArtisanServiceSystem::blacksmithProfile("karak_nain", 10, 6, 0);
    assert(karakCrisis.qualityScore < karakForge.qualityScore);

    // 6. Regional specialty appears in city economic report and Palentopia/Lymerie access checks work.
    const std::vector<std::string> infoLines = CityEconomyDynamicsSystem::informationLines("karak_nain", 10, 0, 0);
    bool hasRegionalLine = false;
    for (const std::string& line : infoLines)
    {
        if (line.find("Production régionale signature") != std::string::npos)
        {
            hasRegionalLine = true;
            break;
        }
    }
    assert(hasRegionalLine);

    Player traveler;
    traveler.setLoadedProgress(25, 0, traveler.getMaxHp());
    traveler.recordBossVictoryInRegistry(1);
    traveler.recordBossVictoryInRegistry(2);
    const City* palentopia = City::findById("palentopia");
    assert(palentopia != nullptr);
    assert(!CityTravelRules::evaluateAccess(traveler, *palentopia).allowed);
    traveler.grantTitle("Aventurier");
    assert(CityTravelRules::evaluateAccess(traveler, *palentopia).allowed);

    std::cout << "CityArtisanServiceSystemTest OK\n";
    return 0;
}

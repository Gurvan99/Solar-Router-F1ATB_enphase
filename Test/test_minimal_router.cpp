#include "../firmware-minimal/RouterCore.h"
#include "../firmware-minimal/LegacyImportCore.h"

#include <cmath>
#include <cstdlib>
#include <iostream>

namespace {

int echecs = 0;

void verifier(bool condition, const char* message) {
  if (!condition) {
    std::cerr << "ECHEC : " << message << '\n';
    ++echecs;
  }
}

void testerHoraires() {
  verifier(RouteurMinimal::DansPlageHoraire(8 * 60, 7 * 60, 22 * 60),
           "une plage de jour inclut son début");
  verifier(!RouteurMinimal::DansPlageHoraire(22 * 60, 7 * 60, 22 * 60),
           "une plage de jour exclut sa fin");
  verifier(RouteurMinimal::DansPlageHoraire(23 * 60, 22 * 60, 6 * 60),
           "une plage traversant minuit inclut la soirée");
  verifier(RouteurMinimal::DansPlageHoraire(3 * 60, 22 * 60, 6 * 60),
           "une plage traversant minuit inclut le matin");
  verifier(!RouteurMinimal::DansPlageHoraire(12 * 60, 22 * 60, 6 * 60),
           "une plage traversant minuit exclut midi");
  verifier(!RouteurMinimal::DansPlageHoraire(12 * 60, 10 * 60, 10 * 60),
           "une plage de durée nulle est invalide");
}

void testerTemperatures() {
  const float temperatures[] = {18.5f, 90.0f, 0.0f, 0.0f};
  const bool valides[] = {true, false, false, false};
  verifier(RouteurMinimal::TemperatureAutorisee(0, temperatures, valides,
                                                10.0f, 25.0f),
           "un canal valide dans sa plage autorise la sortie");
  verifier(!RouteurMinimal::TemperatureAutorisee(1, temperatures, valides,
                                                 10.0f, 100.0f),
           "une mesure invalide n'autorise pas une sortie conditionnée");
  verifier(!RouteurMinimal::TemperatureAutorisee(0, temperatures, valides,
                                                 20.0f, 25.0f),
           "une température sous le seuil bloque la sortie");
  verifier(RouteurMinimal::TemperatureAutorisee(-1, temperatures, valides,
                                                20.0f, 25.0f),
           "une sortie sans canal configuré ne dépend pas d'une température");
}

void testerReserveBatterie() {
  verifier(std::fabs(RouteurMinimal::CalculerReserveBatterie(
                         500, true, 20.0f, 18.0f, 300.0f, 50, 10) -
                     310.0f) < 0.01f,
           "la réserve est plafonnée à la charge mesurée et ajoute l'amorce");
  verifier(std::fabs(RouteurMinimal::CalculerReserveBatterie(
                         500, true, 20.0f, 18.0f, 0.0f, 50, 10) -
                     10.0f) < 0.01f,
           "l'amorce s'applique lorsque la batterie commence à charger");
  verifier(RouteurMinimal::CalculerReserveBatterie(
               500, false, 20.0f, 18.0f, 300.0f, 50, 10) == 0.0f,
           "une température invalide désactive la réserve conditionnelle");
  verifier(RouteurMinimal::CalculerReserveBatterie(
               500, true, 20.0f, 18.0f, 300.0f, 90, 10) == 0.0f,
           "la réserve cesse lorsque le SOC atteint 90 pour cent");
}

void testerRegulationSorties() {
  const float reserves[] = {0, 0, 0, 0};
  const bool eligibles[] = {true, true, false, true};
  const float puissances[] = {1000, 1000, 1000, 1000};
  const float seuilsMarche[] = {-100, -100, -100, -100};
  const float seuilsArret[] = {50, 50, 50, 50};
  const bool actuels[] = {false, false, false, false};
  bool souhaites[] = {false, false, false, false};

  RouteurMinimal::EvaluerSorties(-500.0f, reserves, eligibles, puissances,
                                seuilsMarche, seuilsArret, actuels, souhaites);
  verifier(souhaites[0], "la première sortie démarre sur surplus disponible");
  verifier(!souhaites[1], "la priorité évite de démarrer la deuxième charge");
  verifier(!souhaites[2], "une sortie inéligible est toujours arrêtée");
  verifier(!souhaites[3], "la puissance nominale déjà appelée est compensée");

  const bool etatHysteresis[] = {true, false, false, false};
  RouteurMinimal::EvaluerSorties(0.0f, reserves, eligibles, puissances,
                                seuilsMarche, seuilsArret, etatHysteresis,
                                souhaites);
  verifier(souhaites[0], "l'hystérésis conserve une sortie dans sa zone neutre");

  RouteurMinimal::EvaluerSorties(1500.0f, reserves, eligibles, puissances,
                                seuilsMarche, seuilsArret, etatHysteresis,
                                souhaites);
  verifier(!souhaites[0], "un import supérieur au seuil arrête la sortie");
}

RouteurMinimal::PeriodeAncienne periodeAncienne(
    int fin, int type, int seuilMarche = -100, int seuilArret = 50,
    int canalTemperature = -1, int temperatureInf = -1600,
    int temperatureSup = -1600, bool conditionExterne = false,
    bool securiteForcee = false) {
  RouteurMinimal::PeriodeAncienne periode = {
      fin,          type,          seuilMarche, seuilArret,
      canalTemperature, temperatureInf, temperatureSup,
      conditionExterne, securiteForcee};
  return periode;
}

void testerMigrationAnciennesActions() {
  using RouteurMinimal::ConvertirActionAncienne;
  using RouteurMinimal::ReglesActionMigree;

  const bool sourcesInternes[] = {false, true, true, false};
  verifier(RouteurMinimal::ConvertirCanalTemperatureInterne(
               sourcesInternes, 1) == 0 &&
               RouteurMinimal::ConvertirCanalTemperatureInterne(
                   sourcesInternes, 2) == 1,
           "les canaux DS18B20 sont compactés dans l’ordre des sondes");
  verifier(RouteurMinimal::ConvertirCanalTemperatureInterne(
               sourcesInternes, 0) == -1,
           "une source non DS18B20 ne devient pas un canal local");
  verifier(!RouteurMinimal::SecuriteThermiqueAncienneActive(1600, 1600) &&
               RouteurMinimal::SecuriteThermiqueAncienneActive(50, 600),
           "les sentinelles thermiques désactivées ne bloquent pas la conversion");

  ReglesActionMigree regles = {};
  const RouteurMinimal::PeriodeAncienne journee[] = {
      periodeAncienne(2400, 3)};
  verifier(ConvertirActionAncienne(journee, 1, 1, -1600, regles),
           "une action relais de routage sur 24 h est convertible");
  verifier(!regles.horaireActif && regles.seuilMarcheW == -100 &&
               regles.seuilArretW == 50,
           "la plage complète et les seuils sont repris");

  const RouteurMinimal::PeriodeAncienne jour[] = {
      periodeAncienne(700, 1), periodeAncienne(2200, 3),
      periodeAncienne(2400, 1)};
  verifier(ConvertirActionAncienne(jour, 3, 1, 450, regles),
           "une seule plage de routage journalière est convertible");
  verifier(regles.horaireActif && regles.debutMinute == 420 &&
               regles.finMinute == 1320 &&
               regles.seuilReserveBatterie == 45.0f,
           "les heures centièmes et le seuil de réserve sont convertis");

  const RouteurMinimal::PeriodeAncienne nuit[] = {
      periodeAncienne(500, 3), periodeAncienne(2200, 1),
      periodeAncienne(2400, 3)};
  verifier(ConvertirActionAncienne(nuit, 3, 1, -1600, regles),
           "deux segments de routage adjacents à minuit sont convertibles");
  verifier(regles.debutMinute == 1320 && regles.finMinute == 300,
           "la plage nocturne traverse minuit");

  const RouteurMinimal::PeriodeAncienne temperature[] = {
      periodeAncienne(2400, 3, -100, 50, 2, 600, -1600)};
  verifier(ConvertirActionAncienne(temperature, 1, 1, -1600, regles) &&
               regles.canalTemperature == 2 &&
               regles.temperatureMax == 60.0f,
           "une limite de température simple est convertie en degrés");

  const RouteurMinimal::PeriodeAncienne triac[] = {
      periodeAncienne(2400, 4)};
  verifier(!ConvertirActionAncienne(triac, 1, 1, -1600, regles),
           "un ancien mode triac n'est pas converti en sortie binaire");
  const RouteurMinimal::PeriodeAncienne modeForce[] = {
      periodeAncienne(2400, 2)};
  verifier(!ConvertirActionAncienne(modeForce, 1, 1, -1600, regles),
           "une période forcée ON n'est pas convertie en routage");
  const RouteurMinimal::PeriodeAncienne conditions[] = {
      periodeAncienne(2400, 3, -100, 50, -1, -1600, -1600, true)};
  verifier(!ConvertirActionAncienne(conditions, 1, 1, -1600, regles),
           "une condition dépendant d'une autre action est ignorée");
  const RouteurMinimal::PeriodeAncienne securiteForcee[] = {
      periodeAncienne(2400, 3, -100, 50, -1, -1600, -1600, false, true)};
  verifier(!ConvertirActionAncienne(securiteForcee, 1, 1, -1600, regles),
           "un forçage thermique legacy n'est pas assimilé à un seuil simple");
  const RouteurMinimal::PeriodeAncienne hysteresis[] = {
      periodeAncienne(2400, 3, -100, 50, 0, 200, 300)};
  verifier(!ConvertirActionAncienne(hysteresis, 1, 1, -1600, regles),
           "une hystérésis thermique legacy n'est pas réduite à une limite simple");

  const RouteurMinimal::PeriodeAncienne plagesMultiples[] = {
      periodeAncienne(300, 3), periodeAncienne(600, 1),
      periodeAncienne(900, 3), periodeAncienne(2400, 1)};
  verifier(!ConvertirActionAncienne(plagesMultiples, 4, 1, -1600, regles),
           "plusieurs plages non contiguës sont refusées");
  verifier(!ConvertirActionAncienne(journee, 1, 4, -1600, regles),
           "un ancien mode d'action autre que relais est refusé");
}

}  // namespace

int main() {
  testerHoraires();
  testerTemperatures();
  testerReserveBatterie();
  testerRegulationSorties();
  testerMigrationAnciennesActions();
  if (echecs != 0) {
    std::cerr << echecs << " test(s) en échec.\n";
    return EXIT_FAILURE;
  }
  std::cout << "Tous les tests du cœur de régulation sont passés.\n";
  return EXIT_SUCCESS;
}

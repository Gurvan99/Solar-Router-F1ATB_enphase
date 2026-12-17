#pragma once

// Arduino genere aussi le prototype des fonctions .ino exclues par le preprocesseur.
enum class ErreurDiagnostic;

#if defined(ROUTEUR_DIAGNOSTIC_WEB) && !defined(ROUTEUR_BUILD_LIGHT)
#error "ROUTEUR_DIAGNOSTIC_WEB est reserve au build light"
#endif

#ifdef ROUTEUR_DIAGNOSTIC_WEB
#include <stdint.h>

enum class EtapeDiagnostic {
  Boucle, Web, Html, AjaxData, AjaxActions, AjaxRapide, Historique,
  Zendure, Connexion3CT, Attente3CT, Lecture3CT, Analyse3CT,
  ConnexionBatterie, AttenteBatterie, LectureBatterie, AnalyseBatterie,
  MQTT, Tempo, Temperature, Routeurs, CommandeHTTP, PureControl, Pellets,
  Journal, Reseau, Nombre
};

enum class ErreurDiagnostic {
  Reessai3CT, Connexion3CT, Timeout3CT, Reponse3CT,
  ConnexionBatterie, TimeoutBatterie, ReponseBatterie, NiveauBatterie,
  WifiDeconnexion, MemoireTLS, Nombre
};

struct MesureDiagnostic {
  uint32_t appels = 0;
  uint32_t derniereUs = 0;
  uint32_t maximumUs = 0;
  uint32_t depassements = 0;
  uint32_t picMillis = 0;
  uint32_t dernierLentMillis = 0;

  void Ajouter(uint32_t dureeUs, uint32_t maintenant) {
    appels++;
    derniereUs = dureeUs;
    if (dureeUs > maximumUs) {
      maximumUs = dureeUs;
      picMillis = maintenant;
    }
    if (dureeUs > 100000) {
      depassements++;
      dernierLentMillis = maintenant;
    }
  }
};

class ChronometreDiagnostic {
 public:
  explicit ChronometreDiagnostic(EtapeDiagnostic etape);
  ~ChronometreDiagnostic();
  ChronometreDiagnostic(const ChronometreDiagnostic &) = delete;
  ChronometreDiagnostic &operator=(const ChronometreDiagnostic &) = delete;

 private:
  EtapeDiagnostic etape_;
  uint32_t debutUs_;
};

void DiagnosticCompter(ErreurDiagnostic erreur);
void DiagnosticOctets(bool batterie, uint32_t octets);

#define DIAGNOSTIC_CHRONO(etape) ChronometreDiagnostic chronoDiagnostic(EtapeDiagnostic::etape)
#define DIAGNOSTIC_ERREUR(erreur) DiagnosticCompter(ErreurDiagnostic::erreur)
#define DIAGNOSTIC_OCTETS(batterie, octets) DiagnosticOctets(batterie, octets)
#else
#define DIAGNOSTIC_CHRONO(etape) ((void)0)
#define DIAGNOSTIC_ERREUR(erreur) ((void)0)
#define DIAGNOSTIC_OCTETS(batterie, octets) ((void)0)
#endif

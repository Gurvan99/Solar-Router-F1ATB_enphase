#pragma once
// Outils sans dépendance Arduino (testables nativement) pour borner la mémoire et la durée
// des échanges réseau.
#include <stddef.h>
#include <stdint.h>

// mbedTLS est compilé avec CONFIG_MBEDTLS_SSL_MAX_CONTENT_LEN=16384 : une session réserve deux
// tampons d'environ 16,7 Ko (entrée/sortie) plus le contexte, soit ~40 Ko de RAM interne.
// En dessous de ces seuils la négociation échouerait et épuiserait le tas commun au serveur web.
static const uint32_t TLS_BLOC_MIN_OCTETS = 18000;
static const uint32_t TLS_LIBRE_MIN_OCTETS = 45000;
static const unsigned long TLS_NEGOCIATION_MAX_S = 10;  // défaut du core : 120 s

inline bool MemoirePermetTLS(uint32_t libre, uint32_t blocMax) {
  return libre >= TLS_LIBRE_MIN_OCTETS && blocMax >= TLS_BLOC_MIN_OCTETS;
}

// Détecte la fin d'une réponse HTTP/1.x sans attendre la fermeture par le serveur :
// fin du corps selon Content-Length, sinon fin du premier objet JSON équilibré.
class FinReponseHTTP {
 public:
  void Ajouter(char c) {
    if (!enteteFini_) {
      AjouterEntete(c);
      return;
    }
    octetsCorps_++;
    if (longueurCorps_ >= 0) return;
    if (dansChaine_) {
      if (echappement_) echappement_ = false;
      else if (c == '\\') echappement_ = true;
      else if (c == '"') dansChaine_ = false;
      return;
    }
    if (c == '"' && profondeur_ > 0) dansChaine_ = true;
    else if (c == '{') {
      profondeur_++;
      jsonCommence_ = true;
    } else if (c == '}' && profondeur_ > 0) profondeur_--;
  }

  bool Complete() const {
    if (!enteteFini_) return false;
    if (longueurCorps_ >= 0) return octetsCorps_ >= static_cast<uint32_t>(longueurCorps_);
    return jsonCommence_ && profondeur_ == 0;
  }

 private:
  void AjouterEntete(char c) {
    if (c == '\r') return;
    if (c != '\n') {
      if (tailleLigne_ < sizeof(ligne_) - 1) ligne_[tailleLigne_++] = c;
      else ligneTronquee_ = true;
      return;
    }
    if (tailleLigne_ == 0 && !ligneTronquee_) {
      enteteFini_ = true;
      return;
    }
    ligne_[tailleLigne_] = '\0';
    if (!ligneTronquee_) AnalyserLongueur();
    tailleLigne_ = 0;
    ligneTronquee_ = false;
  }

  void AnalyserLongueur() {
    static const char cle[] = "content-length:";
    for (size_t i = 0; cle[i] != '\0'; i++) {
      char c = ligne_[i];
      if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
      if (c != cle[i]) return;
    }
    const char *p = ligne_ + sizeof(cle) - 1;
    while (*p == ' ' || *p == '\t') p++;
    int32_t valeur = 0;
    bool chiffre = false;
    while (*p >= '0' && *p <= '9' && valeur < 10000000) {
      valeur = valeur * 10 + (*p++ - '0');
      chiffre = true;
    }
    if (chiffre) longueurCorps_ = valeur;
  }

  char ligne_[48] = {};
  size_t tailleLigne_ = 0;
  bool ligneTronquee_ = false;
  bool enteteFini_ = false;
  int32_t longueurCorps_ = -1;
  uint32_t octetsCorps_ = 0;
  uint32_t profondeur_ = 0;
  bool jsonCommence_ = false;
  bool dansChaine_ = false;
  bool echappement_ = false;
};

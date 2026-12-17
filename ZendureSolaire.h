#ifndef ZENDURE_SOLAIRE_H
#define ZENDURE_SOLAIRE_H

#include <cerrno>
#include <climits>
#include <cmath>
#include <cstdlib>
#include <cstring>

namespace ZendureSolaire {

inline bool LirePuissance(const char* json, const char* nomChamp,
                          float& puissance) {
  if (json == nullptr || nomChamp == nullptr || nomChamp[0] == '\0') return false;

  const size_t longueurChamp = std::strlen(nomChamp);
  const char* p = json;
  while ((p = std::strstr(p, nomChamp)) != nullptr) {
    if (p > json && p[-1] == '"' && p[longueurChamp] == '"') break;
    p += longueurChamp;
  }
  if (p == nullptr) return false;

  p += longueurChamp + 1;
  while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') p++;
  if (*p != ':') return false;
  p++;
  while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') p++;

  const char* finNombre = p;
  if (*finNombre == '0') {
    finNombre++;
    if (*finNombre >= '0' && *finNombre <= '9') return false;
  } else if (*finNombre >= '1' && *finNombre <= '9') {
    while (*finNombre >= '0' && *finNombre <= '9') finNombre++;
  } else {
    return false;
  }
  if (*finNombre == '.') {
    finNombre++;
    if (*finNombre < '0' || *finNombre > '9') return false;
    while (*finNombre >= '0' && *finNombre <= '9') finNombre++;
  }
  if (*finNombre == 'e' || *finNombre == 'E') {
    finNombre++;
    if (*finNombre == '+' || *finNombre == '-') finNombre++;
    if (*finNombre < '0' || *finNombre > '9') return false;
    while (*finNombre >= '0' && *finNombre <= '9') finNombre++;
  }

  errno = 0;
  char* finConversion = nullptr;
  const float valeur = std::strtof(p, &finConversion);
  if (finConversion != finNombre || errno == ERANGE || !std::isfinite(valeur)) {
    return false;
  }

  while (*finNombre == ' ' || *finNombre == '\t' || *finNombre == '\r' || *finNombre == '\n') finNombre++;
  if (*finNombre != ',' && *finNombre != '}' && *finNombre != ']') return false;

  puissance = valeur;
  return true;
}

inline bool LirePuissance(const char* json, float& puissance) {
  return LirePuissance(json, "solarInputPower", puissance);
}

inline bool IntegrerEnergie(double& energieWh, float puissanceW,
                            unsigned long dureeMs) {
  if (!std::isfinite(energieWh) || !std::isfinite(puissanceW) || puissanceW < 0) {
    return false;
  }

  const double energieAjoutee =
      static_cast<double>(puissanceW) * static_cast<double>(dureeMs) / 3600000.0;
  if (!std::isfinite(energieAjoutee)) return false;

  const double nouveauCumul = energieWh + energieAjoutee;
  if (!std::isfinite(nouveauCumul)) return false;
  energieWh = nouveauCumul;
  return true;
}

inline bool ArrondirEnergieWh(double energieWh, unsigned long& energieEntiereWh) {
  const long double energieArrondie =
      static_cast<long double>(energieWh) + 0.5L;
  const long double limiteExclusive =
      static_cast<long double>(ULONG_MAX) + 1.0L;
  if (!std::isfinite(energieWh) || energieWh < 0 ||
      energieArrondie >= limiteExclusive) {
    return false;
  }
  energieEntiereWh = static_cast<unsigned long>(energieArrondie);
  return true;
}

}  // namespace ZendureSolaire

#endif

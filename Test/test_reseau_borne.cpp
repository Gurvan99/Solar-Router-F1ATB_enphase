#include "../ReseauBorne.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static bool Complete(const char *reponse, size_t *octetsLus = nullptr) {
  FinReponseHTTP fin;
  for (size_t i = 0; reponse[i] != '\0'; i++) {
    fin.Ajouter(reponse[i]);
    if (fin.Complete()) {
      if (octetsLus) *octetsLus = i + 1;
      return true;
    }
  }
  return false;
}

int main() {
  // Content-Length : fin exacte du corps, sans attendre la fermeture de la connexion.
  const char *avecLongueur = "HTTP/1.1 200 OK\r\ncontent-LENGTH:  9\r\n\r\n{\"a\":12}\nRESTE";
  size_t lus = 0;
  assert(Complete(avecLongueur, &lus));
  assert(lus == strlen(avecLongueur) - strlen("RESTE"));
  assert(!Complete("HTTP/1.1 200 OK\r\nContent-Length: 20\r\n\r\n{\"a\":1}"));

  // Sans Content-Length : fin du JSON équilibré, accolades dans les chaînes ignorées.
  const char *sansLongueur = "HTTP/1.1 200 OK\r\n\r\n{\"t\":\"}{\\\"}\",\"o\":{\"b\":[1,{}]}}";
  assert(Complete(sansLongueur, &lus) && lus == strlen(sansLongueur));
  assert(!Complete("HTTP/1.1 200 OK\r\n\r\n{\"o\":{\"b\":1}"));
  assert(!Complete("HTTP/1.1 200 OK\r\n\r\n"));

  // Entête incomplet ou accolade dans un en-tête : jamais terminé prématurément.
  assert(!Complete("HTTP/1.1 200 OK\r\nX: {}\r\n"));
  assert(Complete("HTTP/1.1 200 OK\nX: {}\n\n{}"));

  // Ligne d'en-tête trop longue ignorée, sans débordement ni fausse fin d'en-tête.
  char longue[200];
  snprintf(longue, sizeof(longue), "HTTP/1.1 200 OK\r\nX-%0120d: 1\r\n\r\n{}", 0);
  assert(Complete(longue));

  assert(MemoirePermetTLS(TLS_LIBRE_MIN_OCTETS, TLS_BLOC_MIN_OCTETS));
  assert(!MemoirePermetTLS(36304, 17396));  // relevé pendant la lenteur
  assert(!MemoirePermetTLS(100000, TLS_BLOC_MIN_OCTETS - 1));
  assert(MemoirePermetTLS(64252, 57332));    // relevé après redémarrage

  puts("Reseau borne : fin de reponse HTTP et garde memoire TLS OK.");
}

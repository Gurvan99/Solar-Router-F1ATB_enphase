# Makefile pour les tests unitaires de la réserve batterie Zendure
#
# Ce Makefile permet de compiler et exécuter les tests unitaires
# sans dépendre de l'environnement ESP32.

# Configuration
CXX = g++
CXXFLAGS = -std=c++11 -Wall -Wextra -pedantic -g
TARGET = test_reserve_batterie
DIAGNOSTIC_TARGET = test_diagnostic_light

# Cibles
all: $(TARGET)

$(TARGET): $(TARGET).cpp ../ZendureReserve.h ../ZendureSolaire.h ../GestionOverproductionBody.inc
	$(CXX) $(CXXFLAGS) -o $@ $<

test: $(TARGET)
	@echo "Exécution des tests unitaires..."
	./$(TARGET)

run: test

$(DIAGNOSTIC_TARGET): $(DIAGNOSTIC_TARGET).cpp ../DiagnosticLight.h ../DiagnosticLight.ino diagnostic_stubs/esp_heap_caps.h diagnostic_stubs/esp_arduino_version.h
	$(CXX) $(CXXFLAGS) -Idiagnostic_stubs -o $@ $<

diagnostic-test: $(DIAGNOSTIC_TARGET)
	./$(DIAGNOSTIC_TARGET)

test_reseau_borne: test_reseau_borne.cpp ../ReseauBorne.h
	$(CXX) $(CXXFLAGS) -o $@ $<

reseau-test: test_reseau_borne
	./test_reseau_borne

clean:
	rm -f $(TARGET)
	rm -f $(DIAGNOSTIC_TARGET)
	rm -f test_reseau_borne
	rm -f *.o

.PHONY: all test run diagnostic-test reseau-test clean
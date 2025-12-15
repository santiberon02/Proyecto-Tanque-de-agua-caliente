#include "NTC.h"

NTC::NTC(String nombre, int pin, PubSubClient* c)
    : nombreNTC(nombre), pinNTC(pin), client(c) {
  adcAttachPin(pinNTC);  // Adjunta el pin al ADC
  analogReadResolution(12);  // Configura resolución a 12 bits
  analogSetAttenuation(ADC_11db);  // Ajusta el rango de voltaje
    }

 float NTC::getValorNTC() {
    int adc = analogRead(pinNTC);
  float voltaje = (adc / 4095.0) * 3.3;
  float resistenciaNTC = 10000.0 * (3.3 - voltaje) / voltaje;
  float tempKelvin = 1.0 / (0.001129148 + 0.000234125 * log(resistenciaNTC) + 0.0000000876741 * pow(log(resistenciaNTC), 3));
  float tempCelsius = tempKelvin - 273.15;
  // Guarda la nueva lectura en el buffer
  bufferTemperaturas[indiceBuffer] = tempCelsius;
  indiceBuffer = (indiceBuffer + 1) % NUM_MUESTRAS;
  if (indiceBuffer == 0) bufferLleno = true;
  // Calcula la media móvil
  int cantidad = bufferLleno ? NUM_MUESTRAS : indiceBuffer;
  float suma = 0.0;
  for (int i = 0; i < cantidad; i++) {
    suma += bufferTemperaturas[i];
  }
  float Pv_Temp = suma / cantidad;
  return Pv_Temp;
}

String NTC::getNombreNTC() {
    return nombreNTC;
}

void NTC::publicarTemperatura() {
  float tempActual = getValorNTC();

  // Solo publicar si cambió al menos 1 grado
  if (abs(tempActual - ultimoPvTemp) >= 1.0) {
    String payload = String(tempActual, 1);
    client->publish(nombreNTC.c_str(), payload.c_str());
    ultimoPvTemp = tempActual;
  }
}
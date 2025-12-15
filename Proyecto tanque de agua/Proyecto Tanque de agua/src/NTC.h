#ifndef NTC_H
#define NTC_H

#include <Arduino.h>
#include <PubSubClient.h>
#define NUM_MUESTRAS 5
class NTC {
private:
    String nombreNTC;
    PubSubClient* client;
    int pinNTC;   
    float ultimoPvTemp = -1000.0; 
    float bufferTemperaturas[NUM_MUESTRAS];
    int indiceBuffer = 0;
    bool bufferLleno = false;
public:
    NTC(String nombre, int pin, PubSubClient* c=0);
    String getNombreNTC();
    float getValorNTC();
    void publicarTemperatura();  
};
#endif

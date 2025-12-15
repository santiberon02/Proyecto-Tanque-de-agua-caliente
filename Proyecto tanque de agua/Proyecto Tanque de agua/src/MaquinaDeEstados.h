#ifndef MAQUINA_DE_ESTADOS_H
#define MAQUINA_DE_ESTADOS_H

#include <Arduino.h>
#include <PubSubClient.h>

class estadoMaquina {
private:
    String nombreEstado;
    bool valorEstado;
    bool ultimoValorEnviado;
    PubSubClient* client;   
public:
    estadoMaquina(String nombre, bool valor=false, PubSubClient* c=0);
    String getNombreEstado();
    bool getValorEstado();
    void setValorEstado(bool valor);
    void publicarEstado();  
};
#endif

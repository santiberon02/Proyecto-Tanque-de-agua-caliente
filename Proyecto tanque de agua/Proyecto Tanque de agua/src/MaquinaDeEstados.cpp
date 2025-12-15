#include "MaquinaDeEstados.h"

estadoMaquina::estadoMaquina(String nombre, bool activo, PubSubClient* c)
    : nombreEstado(nombre), valorEstado(activo), client(c) {}

String estadoMaquina::getNombreEstado() {
    return nombreEstado;
}

bool estadoMaquina::getValorEstado() {
    return valorEstado;
}

void estadoMaquina::setValorEstado(bool valor) {
    valorEstado = valor;
    
}

void estadoMaquina::publicarEstado() {
    const char*  valor;
    if (client != 0) {
        String topic = "estado/" + nombreEstado;
        if(valorEstado){
           valor = "true";
        }else{
          valor = "false";
        }
        if(valorEstado!=ultimoValorEnviado){
         client->publish(topic.c_str(), valor);   
        }
        ultimoValorEnviado=valorEstado;

    }
}

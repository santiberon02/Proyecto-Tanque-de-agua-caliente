#include <Arduino.h>
#include <esp32-hal-adc.h>
#include <WiFi.h>
#include <WiFiClientSecure.h> /*Tengo que configurar el cliente seguro por que mi router no me deja conectarme con el servidor MQTT*/
#include <PubSubClient.h>
#include <Preferences.h>
#include <WebServer.h>
#include "secrets.h"
#include "MaquinaDeEstados.h"
#include "NTC.h"
Preferences prefs;
//Declaracion de Pines de entradas//
#define BoyaPin 14
#define Lm35Pin 34
#define Man_RemPin 12
//Declaracion de pines de salidas//
#define ValvulaPin 32
#define CalentadorPin 33
#define LedTOkpin 26
#define LedEstadoWifi 25
#define LedValvulaPin 27
#define LedCalentadorPin 13
//Declaracion de variables globales//
float Sp_Temp;
float Hist_Temp = 5.0; //Histeresis de temperatura
float Pv_Temp;
bool MaquinaDeEstadoAnterior[9];
bool MaquinaDeEstado[9];
#define Cargando_Agua 0
#define Calentando_Agua 1
#define Temperatura_Ok 2
#define Boya_Activada 3
#define Valvula_Abierta 4 
#define Manual_Activada 5
#define Tanque_Lleno 6
#define Inicio_Ciclo 7
#define Fin_Ciclo 8
//Declaracion de funciones//
void Cargar_Agua();
void Calentar_Agua();
void Ciclo();
void reconnect_Mqtt();
void Resepcion_MQTT(char* topic, byte* payload, unsigned int length);
void Configurar_Wifi_Desde_BT();
void Conectar_Wifi();
char bufferGlobal[50]; // tengo problemas con memoria ram
char bufferGlobal2[50]; // tengo problemas con memoria ram
//datos MQTTP
WiFiClientSecure secureClient;
PubSubClient client(secureClient);
char ssidAp[] = "Mi tachito de Agua";
char passwordAp[] = "00000000";
WebServer server(80);
//Creamos los objetos de la clase estadoMaquina
estadoMaquina Boya("Boya",false,&client);
estadoMaquina Valvula("Valvula",false,&client);
estadoMaquina Calentador("Calentador",false,&client);
estadoMaquina Temperatura_OK("Temperatura_OK",false,&client);
estadoMaquina Manual_Activada_("Manual_Activada_",false,&client);
estadoMaquina Inicio_Ciclo_("Inicio_Ciclo_",false,&client);
NTC pvTemperatura("pvTemperatura", Lm35Pin, &client);
void handleRoot() {
  // Página simple con formulario para enviar SSID y PASS
  String html = "<form action='/set' method='GET'>"
                "SSID: <input type='text' name='ssid'><br>"
                "PASS: <input type='text' name='pass'><br>"
                "<input type='submit' value='Enviar'>"
                "</form>";
  server.send(200, "text/html", html);
}

void handleSet() {
  // Buffers fijos para SSID y PASS
  char newSSID[50];
  char newPASS[50];
  server.arg("ssid").toCharArray(newSSID, sizeof(newSSID));
  server.arg("pass").toCharArray(newPASS, sizeof(newPASS));
  // Guardar )
  prefs.begin("wifi", false);
  prefs.putString("ssid", newSSID);   // putString acepta const char*
  prefs.putString("pass", newPASS);
  prefs.end();

  // Mensajes por Serial
  Serial.print("Nuevo SSID: ");
  Serial.println(newSSID);
  Serial.print("Nuevo PASS: ");
  Serial.println(newPASS);

  // Respuesta al cliente web
  server.send(200, "text/html", "Datos recibidos. Reinicia para conectar.");

  // Cambio a modo estación
  WiFi.mode(WIFI_STA);
  Serial.print("Reiniciando ESP32 para aplicar nuevos datos WiFi...");
  ESP.restart(); // Reinicia el ESP32 para aplicar los nuevos datos
}

void setup() {
  Serial.begin(115200);
  pinMode(BoyaPin, INPUT);
  pinMode(Man_RemPin, INPUT);
  pinMode(ValvulaPin, OUTPUT);  
  digitalWrite(ValvulaPin, HIGH); // Cierra la válvula al iniciar
  pinMode(CalentadorPin, OUTPUT);
  digitalWrite(CalentadorPin, HIGH); // Apaga el calentador al iniciar  
  pinMode(LedTOkpin, OUTPUT);
  pinMode(LedEstadoWifi, OUTPUT); // si parpadea esta desconectado, si esta fijo esta conectado
  pinMode(LedValvulaPin, OUTPUT);
  pinMode(LedCalentadorPin, OUTPUT);

  server.stop();
  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_STA);  // WIFI Modo Estación

  prefs.begin("wifi", true);
  prefs.getString("ssid", "").toCharArray(bufferGlobal, sizeof(bufferGlobal));
  prefs.getString("pass", "").toCharArray(bufferGlobal2, sizeof(bufferGlobal2));
  prefs.end();
  WiFi.begin(bufferGlobal, bufferGlobal2); // intento conectarme a red guardada
  Serial.print("Conectando a WiFi");
  int startAttemptTime = millis(); // durante 20 s intento mientras led parpadea
  bool LedEstadoWifiAux = false;
  while (WiFi.status() != WL_CONNECTED && millis() - startAttemptTime < 30000) {
    Serial.print(".");
    delay(500);
    LedEstadoWifiAux = !LedEstadoWifiAux;
    digitalWrite(LedEstadoWifi, LedEstadoWifiAux); 
    }
    if (WiFi.status() == WL_CONNECTED) {
      Serial.println("");
      Serial.println("WiFi conectado");  // no anda sin el certificado tls
      digitalWrite(LedEstadoWifi, HIGH); // Led fijo indica conexion exitosa
    } else {
      Serial.println("");
      Serial.println("Fallo la conexion WiFi");
      digitalWrite(LedEstadoWifi, LOW); // Led apagado indica fallo de conexion
      WiFi.mode(WIFI_AP);  // Pongo el wifi en modo AP para reconfigurar
      WiFi.softAP(ssidAp, passwordAp);
      server.on("/", handleRoot);
      server.on("/set", handleSet);
      server.begin(); 
    }
    unsigned long startAP = millis();  // guardo el tiempo de inicio

while (WiFi.getMode() == WIFI_AP && millis() - startAP < 120000) {
    server.handleClient();
    LedEstadoWifiAux = !LedEstadoWifiAux;
    digitalWrite(LedEstadoWifi, LedEstadoWifiAux);
    delay(100);
}

secureClient.setInsecure();
client.setServer(mqtt_server, mqtt_port);
client.setKeepAlive(60);
reconnect_Mqtt();
  
}

void loop(){
  if(WiFi.status() != WL_CONNECTED){
    ESP.restart();
  }
  Pv_Temp == pvTemperatura.getValorNTC();
  client.loop();
    if(WiFi.status() == WL_CONNECTED) { 
      reconnect_Mqtt();
      client.loop();
    }
  Serial.print(".");
    if(digitalRead(Man_RemPin) == HIGH){ 
        Inicio_Ciclo_.setValorEstado(true);
        Manual_Activada_.setValorEstado(true);
      } else {
        Manual_Activada_.setValorEstado(false);
      }
      if(Inicio_Ciclo_.getValorEstado() == true){
        Ciclo();
      }
      Boya.publicarEstado();
      Valvula.publicarEstado();
      Calentador.publicarEstado();
      Temperatura_OK.publicarEstado();
      Manual_Activada_.publicarEstado();
      Inicio_Ciclo_.publicarEstado();
      pvTemperatura.publicarTemperatura();
  delay(1000);
  }

void Cargar_Agua(){
  if (digitalRead(BoyaPin) == HIGH){
    // Tanque vacio
    Boya.setValorEstado(false);
    Valvula.setValorEstado(true);
    digitalWrite(ValvulaPin, LOW);      // Acordateeeeeeeeque al modulo de reles le tengo quue mandar bajos xd    
    digitalWrite(LedValvulaPin, HIGH); // Apaga el LED de valvula abierta COMO MI ORTO, PSDT SOY GAY SOY BIEN GAY
  } else {
    // Tanque lleno
    Boya.setValorEstado(true);
    Valvula.setValorEstado(false);
    digitalWrite(ValvulaPin, HIGH);     // CIERRA la válvula
    digitalWrite(LedValvulaPin, LOW); // APAGA el LED de valvula abierta
  }
}

void Calentar_Agua() {
  if (Boya.getValorEstado() == true)
  { if (Calentador.getValorEstado() == true) {
    // Si está encendido, solo apagar si supera el umbral superior
    if (pvTemperatura.getValorNTC() >= (Sp_Temp + Hist_Temp)) {
      Calentador.setValorEstado(false);
      Temperatura_OK.setValorEstado(true);
      Inicio_Ciclo_.setValorEstado(false);
      digitalWrite(CalentadorPin, HIGH);
      digitalWrite(LedCalentadorPin, LOW); 
      digitalWrite(LedTOkpin, HIGH);
    }
  } else {
    // Si está apagado, solo encender si baja del umbral inferior
    if (pvTemperatura.getValorNTC() < (Sp_Temp - Hist_Temp)) {
      Calentador.setValorEstado(true);
      Temperatura_OK.setValorEstado(false);
      digitalWrite(CalentadorPin, LOW);//se enciende con bajo
      digitalWrite(LedCalentadorPin, HIGH);
      digitalWrite(LedTOkpin, LOW);
    }
  }
  }
  if (Boya.getValorEstado() == false)
  {
    // Si el tanque no está lleno, apagar el calentador
    Calentador.setValorEstado(false);
    Temperatura_OK.setValorEstado(false);
    digitalWrite(CalentadorPin, HIGH);
    digitalWrite(LedCalentadorPin, LOW);
    digitalWrite(LedTOkpin, LOW);
  }
}

void Ciclo(){
    Cargar_Agua();
    Calentar_Agua();
}

void Resepcion_MQTT(char* topic, byte* payload, unsigned int length) {
  String mensaje;
  for (unsigned int i = 0; i < length; i++) {
    mensaje += (char)payload[i];
  }

  // Procesar setpoint de temperatura
  if (String(topic) == "spTemperatura") {
    float nuevoSetpoint = mensaje.toFloat();
    if (nuevoSetpoint > 0 && nuevoSetpoint < 100) {  // validación opcional
      Sp_Temp = nuevoSetpoint;
      Serial.println("Nuevo setpoint recibido: " + String(Sp_Temp));
    } else {
      Serial.println("Setpoint fuera de rango: " + mensaje);
    }
  }

  // Procesar control de inicio
  if (String(topic) == "control/inicio") {
    if (mensaje == "true") {
      Inicio_Ciclo_.setValorEstado(true);
      Serial.println("Inicio de ciclo activado por MQTT");
    } else if (mensaje == "false") {
      Inicio_Ciclo_.setValorEstado(false);
      Serial.println("Ciclo detenido por MQTT");
    } 
  }
}

void reconnect_Mqtt() {
  while (!client.connected()) {
    Serial.print("Conectando a MQTT con TLS...");
    String clientId = "ESP32_" + String(random(1000));
    if (client.connect(clientId.c_str(), mqtt_user, mqtt_pass)) {
      Serial.println("✅ Conectado a EMQX Cloud con TLS");
      client.publish("sensor/temperatura", "ESP32 conectado con TLS");
      client.setCallback(Resepcion_MQTT);
      client.subscribe("spTemperatura");
      client.subscribe("control/inicio");
    } else {
      Serial.print("❌ Fallo, rc=");
      Serial.println(client.state());
      delay(2000);
    }
  }
}

void Conectar_Wifi(){
  prefs.begin("wifi", true);
  String ssid = prefs.getString("ssid", "");
  String password = prefs.getString("pass", "");
  prefs.end();
   WiFi.begin(ssid.c_str(), password.c_str());
  Serial.print("Conectando a WiFi");
 int intentos = 0;
while (WiFi.status() != WL_CONNECTED && intentos < 20) {
  delay(500);
  Serial.print(".");
  intentos++;
}
if (WiFi.status() == WL_CONNECTED) {
  Serial.println("\n✅ Conectado!");
  Serial.print("IP asignada: ");
  Serial.println(WiFi.localIP());
} else {
  Serial.println("\n❌ No se pudo conectar");
}
  //secureClient.setInsecure();  // no anda sin el certificado tls
}


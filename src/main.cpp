#include <Arduino.h>
#include <dht11.h>
#include <WiFi.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>
#include <EEPROM.h>
#define MQTT_MAX_PACKET_SIZE 512
#define PH_PIN 33  // Broche analogique A0 pour la lecture du capteur
// Calibration ajustée : tensions mesurées pour Arduino (0-3.3V)
float voltageAtPH7 = 2.35;   // Tension pour pH 7 (en volts)
float voltageAtPH4= 2.77;  // Tension pour pH 4 (en volts)
float pH7 = 7;            // Référence pour pH 7
float pH4 = 2.4;            // Référence pour pH 4
//float pHb;
float pH;
float slope;      // Pente de la courbe pH-tension
float intercept;
dht11 DHT;
#define DHT11_PIN 4
#define LDR 32
#define moisturepin 34
#define RELAY_PUMP_PIN 25
#define RELAY_VANNE_PIN 26
#define RELAY_LED_PIN 14
#define RELAY_FAN_PIN 27
#define highlevelpin 15
boolean niveaubas= false;
boolean niveauhaut= false;
const int seuilmin = 30 ;
const int seuilmax = 50 ;
const int Tseuil = 30;
const int Hseuil = 90; 
const int LDRseuilmin =50; 
const int LDRseuilmax =65;
unsigned prcmoisture ;
unsigned int moisturedata;
String Pompe;
String Electrovanne;
unsigned int value;
unsigned int temperature;
unsigned int humidite;
// unsigned 
unsigned int taux_black;
String Ventilateur;
String LED;
String Niveau_du_reservoir;
bool   modePompe   = true, modeVanne = true, modeLED = true, modeVentilo = true;
String etatPompe, etatVanne, etatLED, etatVentilo;
String fonctionPompe, fonctionVanne, fonctionLED, fonctionVentilo;
const char* SSID     = "inviis_mkt";
const char* PASSWORD = "theLabOfStars@23";
// MQTT
const char* BROKER      = "192.168.100.54";
const int   BROKER_PORT = 18883;
const char* MQTT_USER   = "Urbfarm";
const char* MQTT_PASS   = "@2015#";
bool on_pompe;
bool on_led;
bool on_fan;
bool on_vanne;
WiFiClient espClient;
PubSubClient client(espClient); 
const int eepromSize = 4;
const bool saveState = true;
String clientId;
const char* TOPIC_PUBLISH = "farm/ufarmbox";
const char* TOPIC_RELAIS  = "relais/#";
const char* TOPIC_CMD     = "CMD/#";
void callback(char* topic, byte* payload, unsigned int length) {
  // 1) Reconstruire le payload en string
  String raw = "";
  for (unsigned int i = 0; i < length; i++) {
    raw += (char)payload[i];
  }
  raw.trim();
  Serial.println();
  Serial.println("callback déclenché !");
  Serial.printf("  Topic reçu : \"%s\"\n", topic);
  Serial.printf("  Payload brut : \"%s\"\n", raw.c_str());
  // 2) Parser le JSON
  StaticJsonDocument<64> doc;
  DeserializationError err = deserializeJson(doc, raw);
  if (err) {
    Serial.print("  ! JSON invalide dans callback : ");
    Serial.println(err.c_str());
    return;
  }
  // 3) Extraire la commande
  String cmd = doc["msg"].as<String>();
  cmd.trim();
  Serial.printf("  Commande extraite : \"%s\"\n", cmd.c_str());
  // --- Cas : relais/pompe ---
  if (strcmp(topic, "relais/pompe") == 0) {
    Serial.println("  -> Traitement relais/pompe");
    modePompe = (cmd != "AUTO");
    fonctionPompe = "MANUEL";
    if (cmd == "on") {
      on_pompe = true;
      digitalWrite(RELAY_PUMP_PIN, LOW);
      etatPompe = "on";
      EEPROM.write(0, 1);
      Serial.println("Pompe → ON");
    }
    else if (cmd == "off") {
      on_pompe = false;
      digitalWrite(RELAY_PUMP_PIN, HIGH);
      etatPompe = "off";
      EEPROM.write(0, 0);
      Serial.println("Pompe → OFF");
    }
  }
  // --- Cas : CMD/pompe (mode AUTO / MANU) ---
  else if (strcmp(topic, "CMD/pompe") == 0) {
 
    if(cmd == "AUTO"){
      modePompe = false;
      fonctionPompe = "AUTO";
    } else if(cmd == "MANUEL"){
       modePompe = true;
       fonctionPompe = "MANUEL";
    }
    Serial.printf("  -> Mode pompe = %s\n", fonctionPompe.c_str());
  }
  // --- Cas : relais/electrovanne ---
  else if (strcmp(topic, "relais/vanne") == 0) {
    Serial.println("  -> Traitement relais/vanne");
    modeVanne = (cmd != "AUTO");
    fonctionVanne = "MANUEL";
    if (cmd == "on") {
      on_vanne = true;
      digitalWrite(RELAY_VANNE_PIN, LOW);
      etatVanne = "on";
      EEPROM.write(1, 1);
      
      Serial.println("Electrovanne → ON");
    }
    else if (cmd == "off") {
      on_vanne = false;
      digitalWrite(RELAY_VANNE_PIN, HIGH);
      etatVanne = "off";
      EEPROM.write(1, 0);
      Serial.println("Electrovanne → OFF");
    }
  }
  // --- Cas : CMD/vanne (mode AUTO / MANU) ---
  else if (strcmp(topic, "CMD/vanne") == 0) {
    //fonctionVanne = cmd;
    //modeVanne = (cmd != "AUTO");
    if(cmd == "AUTO"){
      modeVanne = false;
      fonctionVanne = "AUTO";
    } else if(cmd == "MANUEL"){
       modeVanne = true;
       fonctionVanne = "MANUEL";
    }
    Serial.printf("  -> Mode vanne = %s\n", fonctionVanne.c_str());
  }
  // --- Cas : relais/led ---
  else if (strcmp(topic, "relais/LED") == 0) {
    Serial.println("  -> Traitement relais/LED");
    modeLED = (cmd != "AUTO");
    fonctionLED = "MANUEL";
    if (cmd == "on") {
      on_led = true;
      digitalWrite(RELAY_LED_PIN, LOW);
      etatLED = "on";
      EEPROM.write(2, 1);
      Serial.println("LED → ON");
    }
    else if (cmd == "off") {
      on_led = false;
      digitalWrite(RELAY_LED_PIN, HIGH);
      etatLED = "off";
      EEPROM.write(2, 0);
      Serial.println("LED → OFF");
    }
  }
  // --- Cas : CMD/led (mode AUTO / MANU) ---
  else if (strcmp(topic, "CMD/LED") == 0) {
    if(cmd == "AUTO"){
      modeLED = false;
      fonctionLED = "AUTO";
    } else if(cmd == "MANUEL"){
       modeLED = true;
       fonctionLED = "MANUEL";
    }
    Serial.printf("  -> Mode LED = %s\n", fonctionLED.c_str());
  }
  // --- Cas : relais/ventilateur ---
  else if (strcmp(topic, "relais/ventilo") == 0) {
    Serial.println("  -> Traitement relais/ventilo");
    modeVentilo = (cmd != "AUTO");
    fonctionVentilo = "MANUEL";
    if (cmd == "on") {
      on_fan = true;
      digitalWrite(RELAY_FAN_PIN, LOW);
      etatVentilo = "on";
      EEPROM.write(3, 1);
      Serial.println("Ventilateur → ON");
    }
    else if (cmd == "off") {
      on_fan = false;
      digitalWrite(RELAY_FAN_PIN, HIGH);
      etatVentilo = "off";
      EEPROM.write(3, 0);
      Serial.println("Ventilateur → OFF");
    }
  }
  // --- Cas : CMD/ventilo (mode AUTO / MANU) ---
  else if (strcmp(topic, "CMD/ventilo") == 0) {
    if(cmd == "AUTO"){
      modeVentilo = false;
      fonctionVentilo = "AUTO";
    } else if(cmd == "MANUEL"){
       modeVentilo = true;
       fonctionVentilo = "MANUEL";
    }
    Serial.printf("  -> Mode ventilateur = %s\n", fonctionVentilo.c_str());
  }

  EEPROM.commit();
}


void reconnect() {
  while (!client.connected()) {
    Serial.print("→ MQTT connecting… ");
    if (client.connect(clientId.c_str(), MQTT_USER, MQTT_PASS)) {
      Serial.println("OK");
      bool subRelay = client.subscribe(TOPIC_RELAIS);
      bool subCmd   = client.subscribe(TOPIC_CMD);
      Serial.printf("   subscribe(relais/#) → %s\n", subRelay ? "OK" : "FAIL");
      Serial.printf("   subscribe(CMD/#)     → %s\n", subCmd   ? "OK" : "FAIL");
      if (client.publish(TOPIC_PUBLISH, "test_connexion")) {
        Serial.println("test publish OK");
      } else {
        Serial.printf("test publish FAILED, state=%d\n", client.state());
      }
    } else {
      Serial.printf("FAIL rc=%d, retry in 2s\n", client.state());
      delay(2000);
    }
  }
}


void setup(){
  Serial.begin(115200);
  delay(100);
  clientId = "esp32-" + String(WiFi.macAddress());
  Serial.println("DHT TEST PROGRAM ");
  Serial.print("LIBRARY VERSION: ");
  Serial.println(DHT11LIB_VERSION);
  Serial.println();
   slope = (pH7 - pH4) / (voltageAtPH7 - voltageAtPH4);  // Ici, la pente sera négative
   intercept = pH7 - slope * voltageAtPH7;
  Serial.println("Calibration terminée !");
   Serial.print("Pente: ");
   Serial.println(slope, 5);
   Serial.print("Intercept: ");
   Serial.println(intercept, 5);
  pinMode(RELAY_PUMP_PIN, OUTPUT);
  pinMode(RELAY_VANNE_PIN, OUTPUT);
  pinMode(RELAY_LED_PIN,   OUTPUT);
  pinMode(RELAY_FAN_PIN,   OUTPUT);
 pinMode(highlevelpin, INPUT);
 pinMode(moisturepin, INPUT);
 pinMode(LDR, INPUT);
 temperature = 24;
 humidite = 60;
 if (saveState) { EEPROM.begin(eepromSize);}
 if (saveState) {
    etatPompe =   EEPROM.read(0) ? "on" : "off";
    etatVanne =   EEPROM.read(1) ? "on" : "off";
    etatLED =     EEPROM.read(2) ? "on" : "off";
    etatVentilo = EEPROM.read(3) ? "on" : "off";
    
  }
  niveauhaut = digitalRead(highlevelpin);
  if(niveauhaut == LOW){
          Niveau_du_reservoir= "plein";
       } else{
          Niveau_du_reservoir= "remplissage";
       }
  delay(1000);

  modeLED = false;
  modeVanne = false;
  modePompe = false;
  modeVentilo = false;
  fonctionVentilo = "AUTO";
  fonctionLED = "AUTO";
  fonctionVanne = "AUTO";
  fonctionPompe = "AUTO";

  digitalWrite(RELAY_PUMP_PIN,   etatPompe=="on"?LOW:HIGH);
  digitalWrite(RELAY_VANNE_PIN,  etatVanne=="on"?LOW:HIGH);
  digitalWrite(RELAY_LED_PIN,    etatLED=="on"?LOW:HIGH);
  digitalWrite(RELAY_FAN_PIN,    etatVentilo=="on"?LOW:HIGH);
WiFi.begin(SSID, PASSWORD);
while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.println("Connecting to WiFi..");
}
client.setServer(BROKER, BROKER_PORT);
client.setCallback(callback);
reconnect();
} 


void loop(){
 client.loop();
 if (WiFi.status() != WL_CONNECTED) {
    Serial.println("Wi-Fi lost, reconnecting…");
    WiFi.reconnect();     
  }
  if (!client.connected()) {
    Serial.println("MQTT lost, reconnecting…");
    reconnect();
  }
  int chk;
 /// Serial.print("DHT11, \t");
  chk = DHT.read(DHT11_PIN);    // READ DATA
  switch (chk){
    case DHTLIB_OK:  
                //Serial.print("OK,\t"); 
                break;
    case DHTLIB_ERROR_CHECKSUM: 
                //Serial.print("Checksum error,\t"); 
                break;
    case DHTLIB_ERROR_TIMEOUT: 
                //Serial.print("Time out error,\t"); 
                break;
    default: 
               // Serial.print("Unknown error,\t"); 
                break;
  }
  temperature = DHT.temperature;
  humidite = DHT.humidity;
  if (modeVentilo == false){
    if(temperature >= Tseuil||humidite>= Hseuil){
      digitalWrite(RELAY_FAN_PIN, LOW);
      etatVentilo= "on";
    } else {
      digitalWrite(RELAY_FAN_PIN, HIGH);
      etatVentilo= "off";
    } 
  }
 StaticJsonDocument<256> doc;
 doc["temperature"] = temperature;
 doc["humidite"] = humidite;
 doc["moisture"] = prcmoisture;
 doc["pH"] = roundf(pH * 100)/100.0;
 doc["LDR"] = taux_black;
 doc["Reservoir"] = Niveau_du_reservoir;
 doc["vanne"] = etatVanne;
 doc["pompe"] = etatPompe;
 doc["ventilo"] = etatVentilo;
 doc["LED"] = etatLED;
 doc["fnt_pompe"] = fonctionPompe;
 doc["fnt_vanne"] = fonctionVanne;
 doc["fnt_LED"] = fonctionLED;
 doc["fnt_ventilo"] = fonctionVentilo;
 char buffer[256];
size_t n = serializeJson(doc, buffer);
 bool ok = client.publish(TOPIC_PUBLISH, buffer, n);
 Serial.printf("→ Publish %s [%uB]: %s\n", TOPIC_PUBLISH, (unsigned)n, ok?"OK":"FAILED");
  if (!ok) Serial.printf("   state=%d\n", client.state());
moisturedata= analogRead(moisturepin);
prcmoisture= map(moisturedata,0, 4095, 0, 100 );
if (modePompe == false){
  if(prcmoisture<= seuilmin){
    digitalWrite(RELAY_PUMP_PIN, LOW);
    etatPompe= "on";
  }else if(prcmoisture >= seuilmax){
    digitalWrite(RELAY_PUMP_PIN, HIGH);
    etatPompe= "off";
  }
}
  niveauhaut = digitalRead(highlevelpin);
  Serial.println(niveauhaut);
  if (modeVanne == false){
    if(niveauhaut == LOW){
      digitalWrite(RELAY_VANNE_PIN, HIGH);
      etatVanne= "off";
      Niveau_du_reservoir= "plein";
    } else{
      digitalWrite(RELAY_VANNE_PIN, LOW);
      etatVanne= "on";
      Niveau_du_reservoir= "remplissage";
    }
  }
  value = analogRead(LDR);
  Serial.println(value);
  taux_black = map(value,0, 4095, 0, 100 );
  Serial.println(taux_black);
  if (modeLED == false){
    if (taux_black >= LDRseuilmax) 
    {digitalWrite(RELAY_LED_PIN, LOW);
      etatLED= "on";
    }else if (taux_black <= LDRseuilmin)
    {
      digitalWrite(RELAY_LED_PIN, HIGH);
      etatLED= "off";
    }
  }
   int rawValue = analogRead(PH_PIN);
   float voltage = rawValue * (3.3 / 4095.0); 
pH = slope * voltage + intercept ;
//pH = constrain(pHb, 1, 14);

if(niveauhaut == LOW){
          Niveau_du_reservoir= "plein";
       } else{
          Niveau_du_reservoir= "remplissage";
       }
  delay(1000);
}
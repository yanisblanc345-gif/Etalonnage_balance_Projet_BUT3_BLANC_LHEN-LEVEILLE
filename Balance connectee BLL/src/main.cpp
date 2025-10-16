
#include <Arduino.h>
#include "HX711.h"
#include "WiFi.h"
#include "esp_wpa2.h"
#include "PubSubClient.h"
const char *mqtt_broker = "XXXXXX";       //You need to complete it with your WIFI IP adress
const char *topic = "IUT/04/masse_u_verif";       //topic for verified weighting scale
const char *topic2 = "IUT/04/masse_u_etalo";        //topic for calibrated weighting scale
const char *topic3 = "IUT/04/Calibration_interne_balance" ;      //topic for internal calibration of the weighting scale
const int mqtt_port = 1883;
WiFiClient espClient;
PubSubClient client(espClient);
#define EAP_IDENTITY "XXXXXXXX"       //complete with your user ID to connect to the WIFI
#define EAP_PASSWORD "XXXXXXX"      //Complete with your password to connect to the WIFI
#define EAP_USERNAME "XXXXXXXX"       //Complete with your username tou connect to the WIFI
const char* ssid = "eduroam";       //Complete with the name of your WIFI
const char *mqtt_username = "";     //Complete with your username if your BROKER as a secured connection
const char *mqtt_password = "";   //Complete with your password if your BROKER as a secured connection

// Initialization of the board to calculate average and standard deviation

const int NB_MESURES = 10;      //Complete with the quantity of measurement you want for your average 
float mesures[NB_MESURES] = {0};
int indexMesure = 0;
bool bufferPlein = false;       //Buffer permit to replace the oldest value of the board with the new if the board is full



void callback(char *topic, byte *payload, unsigned int length) {
  Serial.print("Le message a été envoyé sur le topic : ");
  Serial.println(topic);
  Serial.print("Message:");
  for (int i = 0; i < length; i++) {
    Serial.print((char) payload[i]);
  }
  Serial.println();
  Serial.println("-----------------------");
}

//communication in I2C 
const int LOADCELL_DOUT_PIN = 21;
const int LOADCELL_SCK_PIN = 22;
const int Calibration_Weight = 100; //Complete with the weight you want to use for the intern calibration
HX711 scale;


void setup() {
  Serial.begin(9600);


 //Research of all WIFI around and connection to the one we want
  WiFi.disconnect(true);
  WiFi.begin(ssid, WPA2_AUTH_PEAP, EAP_IDENTITY, EAP_USERNAME, EAP_PASSWORD);
 
  while (WiFi.status() != WL_CONNECTED) {
    delay(1000);
    Serial.print(F("."));
  }
  client.setServer(mqtt_broker, mqtt_port);
  client.setCallback(callback);


//Connection between ESP32 and BROKER
  while (!client.connected()) {
    String client_id = "esp32-client-";
    client_id += String(WiFi.macAddress());
    Serial.printf("La chaîne de mesure %s se connecte au broker MQTT", client_id.c_str());
 
    if (client.connect(client_id.c_str(), mqtt_username, mqtt_password)) {
      Serial.println("La chaîne de mesure est connectée au broker.");
    } else {
      Serial.print("La chaîne de mesure n'a pas réussi à se connecter ... ");
      Serial.print(client.state());
      delay(1000);
    }
  }
  Serial.println("");
  Serial.println(F("L'ESP32 est connecté au WiFi !"));
  delay(1000);


//Internal calibration of the weighting scale
scale.begin(LOADCELL_DOUT_PIN, LOADCELL_SCK_PIN);
scale.set_scale();
scale.tare();
String annonce_calibration = ("Calibration : Put a known weight on the scale of : 100g") ;
client.publish(topic3, (annonce_calibration).c_str()) ;
client.subscribe(topic3);
delay(5000);
float x = scale.get_units(10);
x = x / Calibration_Weight;
scale.set_scale(x);
Serial.println("Calibration finished...");
String fin_calibration = ("calibration finished") ;
client.publish(topic3, (fin_calibration).c_str());
client.subscribe(topic3);
delay(5000);
}

void loop() {

if (scale.is_ready()) {
float masse_lue = scale.get_units(10);


// Start of measurements
mesures[indexMesure] = masse_lue ;
indexMesure = (indexMesure + 1) % NB_MESURES;
if (indexMesure == 0) bufferPlein = true;
  int nb = bufferPlein ? NB_MESURES : indexMesure;
  float somme = 0;
  for (int i = 0; i < nb;  i++) somme += mesures[i];
  float masse_moyenne = somme / nb;       //Average of measurements
 
  float sommeCarres = 0;
  for (int i = 0; i<nb; i++) {
    sommeCarres += pow(mesures[i] - masse_moyenne, 2);
  }
float ecartType = sqrt(sommeCarres / nb) ;      //Standard deviation
float u_fid_mes = ecartType/sqrt(nb);     //fidelity uncertainty
float resol = 0.01;
float u_resol = resol/(2*sqrt(3));      //resolution uncertainty
float EMT = 0.17;     //Maximum permissible error
float U_etalo = 0.057;      //Expanded calibration uncertainty
float incertitude_mes_etalo = sqrt(pow(u_fid_mes, 2) + pow(u_resol, 2) + pow(U_etalo/2, 2));        //Calibration meausurement uncertainty
float incertitude_mes_verif =sqrt(pow(u_fid_mes, 2) + pow(u_resol, 2) + pow(EMT/sqrt(3), 2));       //Verification measurement uncertainty


float U_mes_etalo = 2*incertitude_mes_etalo;
float U_mes_verif = 2*incertitude_mes_verif;
String U_etalotxt = (String(U_mes_etalo));
String U_veriftxt = (String(U_mes_verif));


String massetxt = (String (masse_lue));


String masse_u_etalo = (massetxt + "+/- " + U_etalotxt);
String masse_u_verif = (massetxt + "+/-" + U_veriftxt);

//Communication with the BROKER
client.publish(topic, (masse_u_verif).c_str());
client.publish(topic2, (masse_u_etalo).c_str());
client.subscribe(topic);
client.subscribe(topic2);
client.loop();

} else{
  Serial.println("Scale is not ready.");

}
delay (1000) ;
}















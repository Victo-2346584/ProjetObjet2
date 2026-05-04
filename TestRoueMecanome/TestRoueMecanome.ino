/*
 * Contrôle de 4 moteurs DC avec 2 modules L298N et roues Mecanum
 * Integration Audio I2S + Lecteur SD
 * Equipe 2
 */
#include <ArduinoBLE.h>
#include <SD.h>
#include <SPI.h>
#include <ArduinoSound.h>

// --- CONFIGURATION BLE ---
BLEService nusService("6E400001-B5A3-F393-E0A9-E50E24DCCA9E");
BLECharacteristic rxChar("6E400002-B5A3-F393-E0A9-E50E24DCCA9E", BLEWrite | BLEWriteWithoutResponse, 20);
BLECharacteristic txChar("6E400003-B5A3-F393-E0A9-E50E24DCCA9E", BLENotify, 20);

// --- PINS MOTEURS ---
// Moteur 1 Arriere-Droite 
#define EN_M1   2   
#define IN3_M1  20  
#define IN4_M1  21   

// Moteur 2 avant-Droite
#define EN_M2   3   
#define IN1_M2  0   
#define IN2_M2  1  

// Moteur 3 Arrière-Gauche
#define EN_M3   9   
#define IN3_M3  7   
#define IN4_M3  8   

// Moteur 4 -  Avant-Gauche (D4 libéré pour I2S)
#define EN_M4   6   
#define IN2_M4  A0   
#define IN1_M4  5   

// --- VARIABLES GLOBALES ---
int vitesse = 100;

// --- CONFIGURATION AUDIO & SD ---
const int SD_CS_PIN = 10;
SDWaveFile waveFile;
bool isPlaying = false;
bool sdReady = false;

// Playlist pour la commande "N" (Piste suivante)
const char* playlist[] = {"charle.wav", "track2.wav", "track3.wav"}; // Changez ces noms selon votre carte SD
const int numTracks = 3;
int currentTrack = 0;


void setup() {
  Serial.begin(115200);

  // Initialisation Moteurs
  pinMode(EN_M1, OUTPUT);
  pinMode(IN3_M1, OUTPUT);
  pinMode(IN4_M1, OUTPUT);

  pinMode(EN_M2, OUTPUT);
  pinMode(IN1_M2, OUTPUT);
  pinMode(IN2_M2, OUTPUT);

  pinMode(EN_M3, OUTPUT);
  pinMode(IN3_M3, OUTPUT);
  pinMode(IN4_M3, OUTPUT);

  pinMode(EN_M4, OUTPUT);
  pinMode(IN1_M4, OUTPUT);
  pinMode(IN2_M4, OUTPUT);

  arreter();

  // Initialisation BLE
  setupBLE();

  // Initialisation Audio/SD
  setupAudio();

  delay(2000);
}

void setupBLE() {
  if (!BLE.begin()) {
    Serial.println("Erreur BLE!");
    while (1);
  }
  
  BLE.setLocalName("Robot2"); // Nom pour l'équipe 2
  
  nusService.addCharacteristic(rxChar);
  nusService.addCharacteristic(txChar);
  BLE.addService(nusService);
  
  BLE.setAdvertisedService(nusService); 
  BLE.advertise();
  Serial.println("BLE Actif - En attente de connexion...");
}

void setupAudio() {
  if (!SD.begin(SD_CS_PIN)) {
    Serial.println("Erreur : Carte SD non detectee");
    sdReady = false;
    return; // On ne bloque pas le robot si pas de SD
  }
  sdReady = true;
  AudioOutI2S.volume(20); // Volume (0 a 100)
}

void loop() {
  BLE.poll();

  if (rxChar.written()) {
    int len = rxChar.valueLength();
    const uint8_t* val = rxChar.value();
    
    for (int i = 0; i < len; i++) {
      char c = (char)val[i];
      traiterCommande(c);
    }
  }
  // La lecture audio I2S est gérée automatiquement en arrière-plan via les interruptions
}

void traiterCommande(char commande) {
  switch (commande) {
    // Commandes de base
    case 'F': avancer(vitesse);           break;
    case 'B': reculer(vitesse);           break;
    case 'S': arreter();                  break;
    
    // Mouvements avancés Mecanum
    case 'L': translationGauche(vitesse); break;
    case 'R': translationDroite(vitesse); break;
    case 'V': rotationGauche(vitesse);    break;
    case 'X': rotationDroite(vitesse);    break;
    
    // Commandes Audio
    case 'P': 
    case 'p': 
      if (sdReady) {
        if (isPlaying) {
          AudioOutI2S.stop();
          isPlaying = false;
        } else {
          waveFile = SDWaveFile(playlist[currentTrack]);
          if (waveFile) {
            AudioOutI2S.loop(waveFile);
            isPlaying = true;
          }
        }
      }
      break;

    case 'N': 
    case 'n': 
      if (sdReady) {
        currentTrack = (currentTrack + 1) % numTracks; // Passe à la piste suivante
        if (isPlaying) {
          AudioOutI2S.stop(); // Stoppe l'actuelle
          waveFile = SDWaveFile(playlist[currentTrack]);
          if (waveFile) {
            AudioOutI2S.loop(waveFile); // Lance la nouvelle
          }
        }
      }
      break;

    // Réglages Vitesse
    case '0' ... '9': vitesse = map(commande - '0', 0, 9, 0, 180); break;
    case 'q': vitesse = 100; break;
    case '+': vitesse = min(180, vitesse + 20); break;
    case '-': vitesse = max(80,   vitesse - 20); break;
  }
}

// --- FONCTIONS DE CONTRÔLE MOTEURS ---

void piloterMoteur(int pinEN, int pinINA, int pinINB, int vit) {
  if (vit > 0) {
    digitalWrite(pinINA, LOW);
    digitalWrite(pinINB, HIGH);
  } else if (vit < 0) {
    digitalWrite(pinINA, HIGH);
    digitalWrite(pinINB, LOW);
  } else {
    digitalWrite(pinINA, LOW);
    digitalWrite(pinINB, LOW);
  }
  analogWrite(pinEN, abs(vit));
}

void setMoteurs(int s1, int s2, int s3, int s4) {
  // Arrière-gauche (Broches inversées)
  piloterMoteur(EN_M3, IN4_M3, IN3_M3, s1);
  // Avant-Gauche (Broches inversées)
  piloterMoteur(EN_M4, IN1_M4, IN2_M4, s2);  
  // Arriere-Droite (Broches inversées)
  piloterMoteur(EN_M1, IN3_M1, IN4_M1, s3);
  // Avant-Droite (Broches inversées)
  piloterMoteur(EN_M2, IN2_M2, IN1_M2, s4);
}

void arreter() { setMoteurs(0, 0, 0, 0); }
void avancer(int v) { setMoteurs(v, v, v, v); }
void reculer(int v) { setMoteurs(-v, -v, -v, -v); }
void translationGauche(int v) { setMoteurs(v, -v, -v, v); }
void translationDroite(int v) { setMoteurs(-v, v, v, -v); }
void rotationGauche(int v) { setMoteurs(-v, -v, v, v); }
void rotationDroite(int v) { setMoteurs(v, v, -v, -v); }
#include <LuaWrapper.h>
#include <SPI.h>
#include <vector>
#include <map>
#include <TFT_eSPI.h>
#include <SD.h>
#include <WiFi.h>
#include <WiFiClient.h>
#include <HTTPClient.h>

#define BUTTON_A 32
#define BUTTON_B 15
#define BUTTON_L 22
#define BUTTON_D 36

#define XPIN 35
#define YPIN 34

#define BUZZER 33

#define CSD 12

#define TFT_CS 5
#define TFT_RST 4
#define TFT_DC 2


const int button[4] = {BUTTON_A, BUTTON_B, BUTTON_L, BUTTON_D};
int menuIndex = 0;
std::vector<String> luaFiles;
bool draw = true;

WiFiServer tcpServer(1234);
WiFiClient tcpClient;

//Adafruit_ILI9341 tft = Adafruit_ILI9341(TFT_CS, TFT_DC, TFT_RST);
TFT_eSPI tft = TFT_eSPI();

LuaWrapper lua;

String keyboard(const char* context);

uint16_t color = tft.color565(0, 0, 0);

static int playSound(lua_State *lua_state) {
  noTone(BUZZER);
  int hz = luaL_checkinteger(lua_state, 1);
  int duration = luaL_checkinteger(lua_state, 2);
  tone(BUZZER, hz, duration);
  return 0;
}

static int luaDelay(lua_State *lua_state) {
  delay(luaL_checkinteger(lua_state, 1));
  return 0;
}

static int luaMillis(lua_State *lua_state) {
  lua_pushnumber(lua_state, millis());
  return 1;
}

static int isPressed(lua_State *lua_state) {
  int touche = luaL_checkinteger(lua_state, 1);
  touche -= 1;
  bool pressed = false;
  bool isGood = true;
  if (touche > 3 || touche < 0) isGood = false;
  if (digitalRead(button[touche]) == LOW && isGood) pressed = true;
  else pressed = false;

  if (pressed) lua_pushboolean(lua_state, true);
  else lua_pushboolean(lua_state, false);
  return 1;
}

static int setColor(lua_State *lua_state) {
  const int red = luaL_checkinteger(lua_state, 1);
  const int green = luaL_checkinteger(lua_state, 2);
  const int blue = luaL_checkinteger(lua_state, 3);
  color = tft.color565(red, green, blue);
  return 0;
}

static int clear(lua_State *lua_state) {
  tft.fillScreen(color);
  return 0;
}

static int drawRect(lua_State *lua_state) {
  const int x = luaL_checkinteger(lua_state, 1);
  const int y = luaL_checkinteger(lua_state, 2);
  const int width = luaL_checkinteger(lua_state, 3);
  const int height = luaL_checkinteger(lua_state, 4);
  tft.fillRect(x, y, width, height, color);
  return 0;
}

static int drawTri(lua_State *lua_state) {
  const int x0 = luaL_checkinteger(lua_state, 1), y0 = luaL_checkinteger(lua_state, 2);
  const int x1 = luaL_checkinteger(lua_state, 3), y1 = luaL_checkinteger(lua_state, 4);
  const int x2 = luaL_checkinteger(lua_state, 5), y2 = luaL_checkinteger(lua_state, 6);
  tft.fillTriangle(x0,y0, x1,y1, x2,y2, color);
  return 0;
}

static int drawCircle(lua_State *lua_state) {
  const int x = luaL_checkinteger(lua_state, 1);
  const int y = luaL_checkinteger(lua_state, 2);
  const int radius = luaL_checkinteger(lua_state, 3);
  tft.fillCircle(x, y, radius, color);
  return 0;
}

static int drawText(lua_State *lua_state) {
  const char* content = luaL_checkstring(lua_state, 1);
  const int x = luaL_checkinteger(lua_state, 2), y = luaL_checkinteger(lua_state, 3);
  const int size = luaL_checkinteger(lua_state, 4);
  tft.setCursor(x, y);       // Position du texte
  tft.setTextColor(color);  // Couleur du texte
  tft.setTextSize(size);          // Taille du texte
  tft.println(content);
  return 0;
}

static int luaKeyboard(lua_State *lua_state) {
  const char* content = luaL_checkstring(lua_state, 1);
  String result = keyboard(content);
  Serial.println(result);
  const char* cresult = result.c_str();
  Serial.println(cresult);
  lua_pushstring(lua_state, cresult);
  return 1;
}

static int getAxis(lua_State *lua_state) {
  int x = analogRead(XPIN);
  int y = analogRead(YPIN);
  lua_pushinteger(lua_state, x);
  lua_pushinteger(lua_state, y);
  return 2;
}

static int luaTouch(lua_State *lua_state) {
  const char* path = luaL_checkstring(lua_state, 1);
  touchFile(path);
  return 0;
}

static int luaNano(lua_State *lua_state) {
  const char* path = luaL_checkstring(lua_state, 1);
  const char* content = luaL_checkstring(lua_state, 2);
  nanoFile(path, content);
  return 0;
}

static int luaRead(lua_State *lua_state) {
  const char* path = luaL_checkstring(lua_state, 1);
  String scontent = readFile(path);
  const char* ccontent = scontent.c_str();
  lua_pushstring(lua_state, ccontent);
  return 0;
}

static int luaLs(lua_State *lua_state) {
  const char* path = luaL_checkstring(lua_state, 1);
  String sdir = listDirectory(path);
  const char* cdir = sdir.c_str();
  lua_pushstring(lua_state, cdir);
  return 0;
}

static int luaMkdir(lua_State *lua_state) {
  const char* path = luaL_checkstring(lua_state, 1);
  makeDirectory(path);
  return 0;
}

static int luaDf(lua_State *lua_state) {
  const char* path = luaL_checkstring(lua_state, 1);
  deleteFile(path);
  return 0;
}

static int luaDd(lua_State *lua_state) {
  const char* path = luaL_checkstring(lua_state, 1);
  deleteDirectory(path);
  return 0;
}

static int luaWifi(lua_State *lua_state) {
  const char* ssid = luaL_optstring(lua_state, 1, "NETGEAR78");
  const char* password = luaL_optstring(lua_state, 2, "exoticjet200");
  connectWifi(ssid, password);
  return 0;
}

static int send(lua_State *lua_state) {
  const char* msg = luaL_checkstring(lua_state, 1);
  const char* ip = luaL_checkstring(lua_state, 2);
  int port = luaL_optinteger(lua_state, 3, 1234);
  tcpClient.stop();
  if (tcpClient.connect(ip, port)) {
    tcpClient.print(msg);
    tcpClient.stop();
    lua_pushboolean(lua_state, true);
  } else lua_pushboolean(lua_state, true);
  return 1;
}

static int receiv(lua_State *lua_state) {
  WiFiClient client = tcpServer.available();
  if (client) {
    String received = client.readStringUntil('\n');
    client.stop();
    const char* creceiv = received.c_str();
    lua_pushstring(lua_state, creceiv);
  } else lua_pushstring(lua_state, "");
  return 1;
}

static int get(lua_State *lua_state) {
  HTTPClient http;
  const char* url = luaL_checkstring(lua_state, 1);
  String response;
  http.begin(String(url));
  int httpCode = http.GET();
  if (httpCode > 0) {
    response = http.getString();
  } else {
    response = "Erreur HTTP: " + String(http.errorToString(httpCode).c_str());
  }
  http.end();
  const char* crep = response.c_str();
  lua_pushstring(lua_state, crep);
  return 1;
}

static int post(lua_State *lua_state) {
  HTTPClient http;
  String response = "";
  const char* url = luaL_checkstring(lua_state, 1);
  const char* data = luaL_checkstring(lua_state, 2);
  const char* headerName = luaL_optstring(lua_state, 3, "X-Foo");
  const char* headerContent = luaL_optstring(lua_state, 4, "");
  http.begin(String(url));
  http.addHeader(String(headerName), String(headerContent));
  http.addHeader("Content-Type", "application/json");
  int httpCode = http.POST(String(data));
  if (httpCode > 0) {
    response = http.getString();
  } else {
    response = "Erreur HTTP: " + String(http.errorToString(httpCode).c_str());
  }
  http.end();
  const char* cresp = response.c_str();
  lua_pushstring(lua_state, cresp);
  return 1;
}
/* FONCTIONS SYSTEME */


void touchFile(const char* path) {  
  File file = SD.open(path, FILE_WRITE);
  if (file) {
    file.close();
  } else {
    Serial.println("Erreur : Impossible de créer ou d'ouvrir le fichier !");
  }
}

void nanoFile(const char* path, const char* content) {  
  File file = SD.open(path, FILE_WRITE);
  if (file) {
    file.print(content);
    file.close();
  } else {
    Serial.println("Erreur : Impossible d'ouvrir le fichier pour écriture !");
  }
}

String readFile(const char* path) {
  String content;
  File file = SD.open(path);
  if (file) {
    while (file.available()) {
      //Serial.write(file.read());
      content += (char)file.read();
    }
    file.close();
  } else {
    Serial.println("Erreur : Impossible d'ouvrir le fichier pour lecture !");
  }
  return content;
}

String listDirectory(const char* path) {
  String content;
  File dir = SD.open(path);
  if (!dir || !dir.isDirectory()) {
    Serial.println("Erreur : Ce n'est pas un répertoire valide !");
    return "";
  }

  File entry;
  while ((entry = dir.openNextFile())) {
    content = content + entry.name();
    if (entry.isDirectory()) {
      content = content + "/\n";
    } else {
      content = content + "\t" + entry.size() + " bytes";
    }
    entry.close();
  }
  return content;
}

void makeDirectory(const char* path) {
  if (SD.mkdir(path)) {
    return;
  } else {
    Serial.println("Erreur : Impossible de créer le dossier !");
  }
}

void deleteFile(const char* path) {
  if (SD.remove(path)) {
    return;
  } else {
    Serial.println("Erreur : Impossible de supprimer le fichier !");
  }
}

void deleteDirectory(const char* path) {
  if (SD.rmdir(path)) {
    return;
  } else {
    Serial.println("Erreur : Impossible de supprimer le dossier (vérifiez qu'il est vide) !");
  }
}

bool executeLuaScript(const char* filePath) {
  File file = SD.open(filePath);

  tft.fillScreen(tft.color565(173, 216, 230));
  tft.setTextSize(3);
  const char* text = "Chargement...";
  int16_t textWidth = tft.textWidth(text);
  int16_t textHeight = tft.fontHeight();
  int16_t tx = (tft.width() - textWidth) / 2;
  int16_t ty = (tft.height() - textHeight) / 2;
  tft.setCursor(tx, ty);
  tft.print(text);

  if (!file) {
    Serial.println("Erreur d'ouverture du fichier Lua.");
    return false;
  }
  // Lire le contenu du fichier
  String luaCode;
  while (file.available()) {
    luaCode += (char)file.read();
  }
  file.close();

  Serial.println(lua.Lua_dostring(&luaCode));

  tft.fillScreen(tft.color565(173, 216, 230));
  tft.setTextSize(3);
  text = "Fermeture...";
  textWidth = tft.textWidth(text);
  textHeight = tft.fontHeight();
  tx = (tft.width() - textWidth) / 2;
  ty = (tft.height() - textHeight) / 2;
  tft.setCursor(tx, ty);
  tft.print(text);
  delay(1500);
  return true;
}

void connectWifi(const char* ssid, const char* password) {
  tft.fillScreen(TFT_BLACK);
  bool draw = true;
  int index = 0;
  WiFi.begin(ssid, password);
  Serial.print("Connexion au WiFi");
  tft.fillScreen(tft.color565(173, 216, 230));
  tft.setTextColor(TFT_WHITE);
  tft.setCursor(15, 112);
  tft.print("Connexion...");
  while (WiFi.status()!=WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\nConnecté !");
  Serial.println("Adresse IP : " + WiFi.localIP().toString());
  tcpServer.begin();
}

// Fonction pour récupérer une liste des fichiers Lua
std::vector<String> getLuaFiles(File dir) {
  std::vector<String> luaFileList;  // Liste pour stocker les noms de fichiers
  while (true) {
    File entry = dir.openNextFile();
    if (!entry) {
      break;
    }
    if (!entry.isDirectory()) {
      String filename = entry.name();
      // Vérifier si le fichier a l'extension .lua
      if (filename.endsWith(".lua")) {
        luaFileList.push_back(filename);  // Ajouter le fichier à la liste
      }
    }
    // Si c'est un répertoire, on peut le parcourir de manière récursive si besoin
    if (entry.isDirectory()) {
      std::vector<String> subDirLuaFiles = getLuaFiles(entry);  // Récupérer les fichiers dans les sous-répertoires
      luaFileList.insert(luaFileList.end(), subDirLuaFiles.begin(), subDirLuaFiles.end());  // Ajouter à la liste
    }
    entry.close();
  }
  return luaFileList;  // Retourner la liste des fichiers
}

void framework() {
  lua.Lua_register("play_sound", (const lua_CFunction) &playSound);
  lua.Lua_register("is_pressed", (const lua_CFunction) &isPressed);
  lua.Lua_register("delay", (const lua_CFunction) &luaDelay);
  lua.Lua_register("millis", (const lua_CFunction) &luaMillis);
  lua.Lua_register("set_color", (const lua_CFunction) &setColor);
  lua.Lua_register("clear", (const lua_CFunction) &clear);
  lua.Lua_register("draw_rect", (const lua_CFunction) &drawRect);
  lua.Lua_register("draw_tri", (const lua_CFunction) &drawTri);
  lua.Lua_register("draw_circle", (const lua_CFunction) &drawCircle);
  lua.Lua_register("draw_text", (const lua_CFunction) &drawText);
  lua.Lua_register("keyboard", (const lua_CFunction) &luaKeyboard);
  lua.Lua_register("get_axis", (const lua_CFunction) &getAxis);
  lua.Lua_register("touch", (const lua_CFunction) &luaTouch);
  lua.Lua_register("edit", (const lua_CFunction) &luaNano);
  lua.Lua_register("open", (const lua_CFunction) &luaRead);
  lua.Lua_register("ls", (const lua_CFunction) &luaLs);
  lua.Lua_register("mkdir", (const lua_CFunction) &luaMkdir);
  lua.Lua_register("del_file", (const lua_CFunction) &luaDf);
  lua.Lua_register("del_dir", (const lua_CFunction) &luaDd);
  lua.Lua_register("connect_wifi", (const lua_CFunction) &luaWifi);
  lua.Lua_register("send", (const lua_CFunction) &send);
  lua.Lua_register("receiv", (const lua_CFunction) &receiv);
  lua.Lua_register("get", (const lua_CFunction) &get);
  lua.Lua_register("post", (const lua_CFunction) &post);
}

void drawMenu() {
  tft.fillRect(0, 0, 320, 200, tft.color565(173, 216, 230));
  tft.fillRect(0, 200, 320, 40, tft.color565(50, 50, 50));
  const char* text = "WilOS"; // Texte à afficher
  tft.setTextSize(3); // Taille du texte
  tft.setTextColor(tft.color565(54, 69, 79)); // Couleur du texte
  int16_t textWidth = tft.textWidth(text);
  int16_t textHeight = tft.fontHeight();
  int16_t tx = (tft.width() - textWidth) / 2;
  int16_t ty = (tft.height() - textHeight) / 2;
  tft.setCursor(tx, ty);
  tft.print(text);

  luaFiles = getLuaFiles(SD.open("/Favorits"));
  tft.setTextSize(1);
  tft.setTextColor(TFT_BLACK);
  if (menuIndex!=0) tft.fillRect(5, 207, 25, 25, tft.color565(245, 245, 220));
  else tft.fillRect(5, 203, 25, 25, tft.color565(245, 245, 220));
  int16_t x = 35;
  int16_t y = 207;
  for (int i=0; i<luaFiles.size(); i++) {
    if (i!=menuIndex-1) {
      tft.fillRoundRect(x, y, 25, 25, 2, tft.color565(255, 165, 0));
      tft.setCursor(x+10, y+10);
    }
    else {
      tft.fillRoundRect(x, y-5, 25, 25, 2, tft.color565(255, 165, 0));
      tft.setCursor(x+10, y+5);
    }
    tft.print(luaFiles[i][0]);
    Serial.println(luaFiles[i]);
    Serial.println(luaFiles[i][0]);
    Serial.println("====================");
    x+=30;
  }
}

void menuApp() {
  delay(200);
  draw = true;
  tft.setTextColor(tft.color565(245, 245, 220));
  String folder[5] = {"Dev", "Office", "Jeux", "Dessin", "Favorits"};
  int index = 0;
  int file = 0;
  int scrolli = 0;
  bool isFile = false;
  luaFiles = getLuaFiles(SD.open("/"+folder[index]));
  while (true) {
    if (digitalRead(BUTTON_A) == LOW) {
      if (isFile) {
        // Exécuter le prog correspondant
        String path = "/" + folder[index] + "/"+ luaFiles[file];
        const char* prog = path.c_str();
        if (!executeLuaScript(prog)) {
          Serial.println("Erreur lors de l'execution.");
        }
        draw = true;
      } else {
        // Changer entre dossier et fichier
        isFile = true;
        file = 0;
        draw = true;
      }
    }
    if (digitalRead(BUTTON_B) == LOW) {
      if (isFile) {
        // Revenir en index normal pour dossier
        isFile = false;
        draw = true;
      } else {
        break;
      }
    }
    if (isFile) {
      if (analogRead(YPIN) <= 100 && file-1>=0) { 
        file--;
        draw=true;
        if (file<scrolli && scrolli!=0) {
          scrolli--;
        }
      }
      else if (analogRead(YPIN) >= 4000 && file+1<=luaFiles.size()) {
        file++;
        draw=true;
        if (file>4) {
          scrolli++;
        }
      }
    } else {
      if (analogRead(YPIN) <= 100 && index-1>=0) { index--; draw=true; luaFiles = getLuaFiles(SD.open("/"+folder[index])); }        // Descend
      else if (analogRead(YPIN) >= 4000 && index+1<=4) { index++; draw=true; luaFiles = getLuaFiles(SD.open("/"+folder[index])); }  // Monte
    }
    if (draw) {
      tft.fillScreen(tft.color565(50, 50, 50));
      // Partie pour poser les bases de l'ui
      tft.drawLine(110, 10, 110, 230, tft.color565(245, 245, 220)); // Ligne du centre
      tft.setTextSize(2);
      tft.setCursor(10, 10);
      tft.print("Dossiers");
      tft.drawLine(10, 40, 100, 40, tft.color565(245, 245, 220));
      tft.setCursor(120, 10);
      tft.print("Applications");
      tft.drawLine(120, 40, 310, 40, tft.color565(245, 245, 220));
      // Partie pour afficher les Dossiers
      for (int i=0; i<5; i++) {
        if (index==i) { tft.fillRoundRect(6, i*35+45, 100, 35, 5, TFT_BLUE); tft.setTextColor(tft.color565(245, 245, 220)); }
        else { tft.fillRoundRect(6, i*35+45, 100, 35, 5, TFT_WHITE); tft.setTextColor(TFT_BLUE); }
        tft.drawRoundRect(6, i*35+45, 100, 35, 5, TFT_BLACK);
        tft.setCursor(10, i*35+50);
        tft.print(folder[i]);
      }
      tft.setTextColor(tft.color565(245, 245, 220));
      // Partie pour afficher les applications
      int y= 0;
      for(int i=scrolli; i<luaFiles.size(); i++) {
        tft.setTextColor(TFT_BLUE);
        tft.setCursor(120, y*35+50);
        if (isFile) {
          if (file==i) {
            tft.fillRoundRect(116, y*35+45, 198, 35, 5, TFT_BLUE);
            tft.setTextColor(tft.color565(245, 245, 220));
          } else tft.fillRoundRect(116, y*35+45, 198, 35, 5, TFT_WHITE);
        } else tft.fillRoundRect(116, y*35+45, 198, 35, 5, TFT_WHITE);
        tft.drawRoundRect(116, y*35+45, 198, 35, 5, TFT_BLACK);
        tft.print(luaFiles[i]);
        tft.setTextColor(tft.color565(245, 245, 220));
        y++;
      }
      draw = false;
    }
    delay(200);
  }
  draw = true;
}

void setup() {
  Serial.begin(115200);
  Serial.println();
  pinMode(button[0], INPUT_PULLUP);
  pinMode(button[1], INPUT_PULLUP);
  pinMode(button[2], INPUT_PULLUP);
  pinMode(button[3], INPUT);

  // Initialisation du lecteur SD
  if (!SD.begin(CSD)) {
    Serial.println("Echec de l'initalisation de la carte SD.");
    Serial.println("Verifier que cette derniere est bien inserer dans le lecteur de carte.");
    return;
  }
  Serial.println("Carte SD initialisee avec succes.");

  framework();

  tft.init();
  tft.setRotation(1); // Réglage de la rotation de l'écran
  tft.fillScreen(TFT_BLACK);
  tft.setTextColor(TFT_WHITE); // Définir la couleur du texte (blanc)
  tft.setTextSize(2);              // Taille du texte (facteur de zoom)
  if (tft.initDMA()) Serial.println("That's good !");
  else Serial.println("bad bad bad... :<");
  delay(200);
}

void loop() {
  if (analogRead(XPIN) >= 4000){
    menuIndex++;
    draw = true;
  }
  else if (analogRead(XPIN) <= 100) {
    menuIndex--;
    draw = true;
  }
  if (menuIndex<0) menuIndex = luaFiles.size();
  if (menuIndex>luaFiles.size()) menuIndex = 0;
  if (digitalRead(BUTTON_A) == LOW) {
    Serial.println(menuIndex);
    if (menuIndex==0) menuApp();
    else {
      String path = "/Favorits/"+luaFiles[menuIndex];
      if (!executeLuaScript(path.c_str())) {
        Serial.println("Erreur lors de l'execution.");
      }
      draw = true;
    }
  }
  if (draw) {
    int x = 5;
    x += 30*menuIndex;
    int y = 207;
    drawMenu();
    draw=false;
  }
  delay(200);
}

String keyboard(const char* context) {
  // ================== Init ========================== //
  String key1[3][10] = {
    {"A", "Z", "E", "R", "T", "Y", "U", "I", "O", "P"},
    {"Q", "S", "D", "F", "G", "H", "J", "K", "L", "M"},
    {"^", "W", "X", "C", "V", "B", "N", ".", "@", "<"}
  };

  String key2[3][10] = {
    {"1", "2", "3", "4", "5", "6", "7", "8", "9", "0"},
    {"-", "/", ":", ";", "(", ")", "&", "\"", "{", "}"},
    {"^", ",", "?", "!", "'", "[", "]", "<", ">", "<"}
  };

  String key3[3][10] = {
    {"1", "2", "3", "4", "5", "6", "7", "8", "9", "0"},
    {"_", "*", "+", "=", "-", "$", ".", "|", "\\", "%"},
    {"^", ",", "?", "!", "'", "[", "]", "<", ">", "<"}
  };
  String universe[3] = {"123", "Espace", "Retour"};
  String key[3][10];  // Déclaration
  int x=0;
  int y=0;
  int tx = 15;
  int ty = 15;
  bool draw=true;
  bool upper=false;
  int whatKey = 0;
  int whoKeyboard = 0;
  char str[150];
  for (int i = 0; i < 3; i++) {
      for (int j = 0; j < 10; j++) {
          key[i][j] = key1[i][j];
      }
  }
  tft.setTextSize(2);
  tft.fillRoundRect(14, 0, 320-24, 120-14, 10, TFT_WHITE);
  tft.fillRoundRect(14, 0, 320-24, 16, 10, TFT_BLACK);
  tft.setTextColor(TFT_WHITE);
  tft.setCursor(22, 0);
  tft.print(context);
  tft.setTextColor(TFT_BLUE);

  // ============================ Boucle du Keyboard ============================== //
  while (true) {
    if (analogRead(XPIN) >= 4000) {
      x++;
      draw=true;
    } else if (analogRead(XPIN) <= 100) {
      x--;
      draw=true;
    }else if (analogRead(YPIN) >= 4000 && whatKey != 1) {
      y++;
      draw=true;
    } else if (analogRead(YPIN) <= 100 && whatKey != 1) {
      y--;
      draw=true;
    }
    if (whatKey == 0) {
      if (x > 9) { x = 0; y++; }
      if (x < 0) { x = 9; y--; }
      if (y > 2) y = 2;
      if (y < 0) y = 0;
    }

    if (digitalRead(BUTTON_B) == LOW) {
      if (whatKey==0) {
        x = 0;
        y = 0;
        draw = true;
        whatKey = 1;
      } else {
        x = 0;
        y = 0;
        draw = true;
        whatKey = 0;
      }
    }

    if (digitalRead(BUTTON_A) == LOW) {
      if (whatKey==0) {
        if (x==9 && y==2) {
          if (tx-6>15) tx = tx-12;
          if (ty>15 && tx-6<15) {
            tft.fillRect(tx, ty, 12, 16, TFT_WHITE);
            tx = 320-15-13;
            ty = ty-16;
          } else {
            tft.fillRect(tx, ty, 12, 16, TFT_WHITE);
          }
          int lenght = strlen(str);
          if (lenght > 0) {
            str[lenght-1] = '\0';
          }
        }
        else if (x==0 && y==2) {
          if(upper) upper=false;
          else upper=true;
          draw = true;
        }
        else {
          tft.setTextColor(TFT_BLACK);
          tft.setCursor(tx, ty);
          tft.print(key[y][x]);
          int lenght = strlen(str);
          str[lenght] = key[y][x][0];
          str[lenght + 1] = '\0';
          tx += 12;
        }
      }
      else if (whatKey==1) {
        if (x==1) {
          int lenght = strlen(str);
          str[lenght] = ' ';
          str[lenght + 1] = '\0';
          tft.setTextColor(TFT_WHITE);
          tft.setCursor(tx, ty);
          tft.print(" ");
          tx += 12;
        } else if (x==2) {
          break;
        } else if (x==0) {
          whoKeyboard++;
          if (whoKeyboard > 2) whoKeyboard = 0;
          if (whoKeyboard == 0) {
            // Exemple : copier les valeurs depuis key2
            for (int i = 0; i < 3; i++) {
                for (int j = 0; j < 10; j++) {
                    key[i][j] = key1[i][j];
                }
            }
          } else if (whoKeyboard == 1) {
            // Exemple : copier les valeurs depuis key2
            for (int i = 0; i < 3; i++) {
                for (int j = 0; j < 10; j++) {
                    key[i][j] = key2[i][j];
                }
            }
          } else if (whoKeyboard == 2) {
            // Exemple : copier les valeurs depuis key2
            for (int i = 0; i < 3; i++) {
                for (int j = 0; j < 10; j++) {
                    key[i][j] = key3[i][j];
                }
            }
          } draw = true;
        }
      }
      if (tx>320-15-12) {
        tx = 15;
        ty += 16;
      }
    }

    if (draw) {
      for (int i=0; i<3; i++) {
        if (x==i && whatKey==1) {
          tft.fillRoundRect(i*102+1+6, 240-32-1, 102, 30, 5, TFT_BLUE);
          tft.setTextColor(TFT_WHITE);
        } else {
          tft.fillRoundRect(i*102+1+6, 240-32-1, 102, 30, 5, TFT_WHITE);
          tft.setTextColor(TFT_BLUE);
        }
        tft.drawRoundRect(i*102+6, 240-32, 104, 32, 5, TFT_BLACK);
        tft.setCursor(i*102+2+6, 240-32+5);
        tft.print(universe[i]);
      }
      for(int i=0; i<3; i++) {
        for (int j=0; j<10; j++) {
          if (x==j && y==i && whatKey==0) {
            tft.fillRoundRect(j*30+1+10, i*30+1+116, 30, 30, 5,TFT_BLUE);
            tft.setTextColor(TFT_WHITE);
          }
          else {
            tft.fillRoundRect(j*30+1+10, i*30+1+116, 30, 30, 5,TFT_WHITE);
            tft.setTextColor(TFT_BLUE);
          }
          tft.drawRoundRect(j*30+10, i*30+116, 32, 32, 5, TFT_BLACK);
          tft.setCursor(j*30+5+10, i*30+5+116);
          if (upper) key[i][j].toUpperCase();
          else key[i][j].toLowerCase();
          tft.print(key[i][j]);
        }
      }
      draw=false;
    }
    delay(200);
  }
  char str2[150];
  strncpy(str2, str, sizeof(str2) - 1);  // La chaîne est copiée et le dernier caractère est '\0'
  str[sizeof(str2) - 1] = '\0';  // Assurer que la chaîne est bien terminée
  String result = String(str2);  // Convertir char* en String
  return result;
}


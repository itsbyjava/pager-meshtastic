#include <Arduino.h>
#include <WiFi.h>
#include <ESPmDNS.h>
#include <WebServer.h>
#include <LittleFS.h>
#include <Preferences.h>
#include <ArduinoJson.h>
#include <U8g2lib.h>
#include "board_pins.h"
#include "meshtastic_tcp.h"
#if __has_include("wifi_secrets.h")
  #include "wifi_secrets.h"
#endif

#ifndef TASTIC_WIFI_SSID
  #define TASTIC_WIFI_SSID ""
#endif
#ifndef TASTIC_WIFI_PASSWORD
  #define TASTIC_WIFI_PASSWORD ""
#endif

WebServer server(80);
Preferences prefs;
U8G2_SSD1306_128X64_NONAME_F_HW_I2C display(U8G2_R0, TP_PIN_OLED_RST, TP_PIN_OLED_SCL, TP_PIN_OLED_SDA);
static const char *WIFI_SSID = TASTIC_WIFI_SSID;
static const char *WIFI_PASSWORD = TASTIC_WIFI_PASSWORD;
static const char *CONFIG_FILE = "/config.json";
JsonDocument config;
String deviceHostname;
bool mdnsStarted = false;
bool mdnsAttempted = false;
bool wifiConnectionLogged = false;
unsigned long lastWifiAttempt = 0;

struct AlarmOutputs { bool led=false, vibration=false, audio=false; } outputs;
struct PagerState { bool alarm=false; String title="Kein Alarm"; String detail="Bereit"; uint8_t page=0; } state;
unsigned long lastDisplay=0, prgDownAt=0;
bool prgWasDown=false;
String lastMeshtasticText="";
uint32_t lastMeshtasticFrom=0;
unsigned long lastMeshtasticAt=0;

const char *DEFAULT_CONFIG = R"json({
 "deviceName":"TasticPager",
 "display":{"home":"overview","pages":["overview","groups","status"]},
 "outputs":{"mode":"simulation","led":false,"vibration":false,"audio":false},
 "meshtastic":{"enabled":false,"host":"","port":4403},
 "groups":[
  {"id":"grp-fw","name":"Feuerwehr","shortName":"FW","enabled":true,"selected":true,"alarmCode":"FW001","priority":1},
  {"id":"grp-rd","name":"Rettungsdienst","shortName":"RD","enabled":true,"selected":true,"alarmCode":"RD001","priority":1},
  {"id":"grp-th","name":"Technische Hilfe","shortName":"TH","enabled":true,"selected":true,"alarmCode":"TH001","priority":2},
  {"id":"grp-ks","name":"Katastrophenschutz","shortName":"KS","enabled":true,"selected":false,"alarmCode":"KS001","priority":2},
  {"id":"grp-info","name":"Information","shortName":"INFO","enabled":true,"selected":false,"alarmCode":"INFO01","priority":3},
  {"id":"grp-son","name":"Sondermeldung","shortName":"SON","enabled":true,"selected":false,"alarmCode":"SON001","priority":2}
 ]
})json";

void setSimulationOutputs(bool led,bool vibration,bool audio){
 outputs.led=led; outputs.vibration=vibration; outputs.audio=audio;
 config["outputs"]["led"]=led; config["outputs"]["vibration"]=vibration; config["outputs"]["audio"]=audio;
 // Physical driver hooks will be wired after safe GPIO/driver selection.
}
void saveConfig(){
 String s; serializeJson(config,s);
 File f=LittleFS.open(CONFIG_FILE,"w"); if(f){f.print(s);f.close();}
 prefs.begin("tasticpager",false); prefs.putString("config",s); prefs.end();
}
void loadConfig(){
 bool ok=false;
 if(LittleFS.exists(CONFIG_FILE)){File f=LittleFS.open(CONFIG_FILE,"r");if(f){ok=deserializeJson(config,f)==DeserializationError::Ok;f.close();}}
 if(!ok){prefs.begin("tasticpager",true);String s=prefs.getString("config","");prefs.end();if(s.length())ok=deserializeJson(config,s)==DeserializationError::Ok;}
 if(!ok){deserializeJson(config,DEFAULT_CONFIG);saveConfig();}
 bool needsSave=false;
 if(!config["meshtastic"].is<JsonObject>()){
  config["meshtastic"]["enabled"]=false;
  config["meshtastic"]["host"]="";
  config["meshtastic"]["port"]=4403;
  needsSave=true;
 } else if(!config["meshtastic"]["port"].is<uint16_t>()){
  config["meshtastic"]["port"]=4403;
  needsSave=true;
 }
 if(needsSave)saveConfig();
}
void sendJson(int status,JsonDocument &doc);

void configureMeshtasticFromConfig(){
 String host=config["meshtastic"]["host"] | "";
 bool enabled=config["meshtastic"]["enabled"] | false;
 uint16_t port=config["meshtastic"]["port"] | 4403;
 meshtasticTcpConfigure(enabled,host.c_str(),port);
}

void onMeshtasticText(uint32_t from,uint32_t to,uint8_t channel,const char *text){
 String message=text?String(text):String();
 if(message.isEmpty())return;
 lastMeshtasticText=message;
 lastMeshtasticFrom=from;
 lastMeshtasticAt=millis();
 Serial.printf("[MESHTASTIC] from=%08lX channel=%u: %s\n",(unsigned long)from,channel,message.c_str());

 for(JsonObject g:config["groups"].as<JsonArray>()){
  if(!(g["enabled"]|false)||!(g["selected"]|false))continue;
  String code=g["alarmCode"] | "";
  if(code.isEmpty()||!message.startsWith(code))continue;
  if(message.length()>code.length()){
   char separator=message.charAt(code.length());
   if(separator!=' '&&separator!=':'&&separator!='-'&&separator!=';')continue;
  }
  state.alarm=true;
  String groupTitle=g["shortName"] | "";
  if(groupTitle.isEmpty())groupTitle=String(g["name"] | "ALARM");
  state.title=groupTitle;
  String detail=message.substring(code.length());
  detail.trim();
  if(detail.isEmpty())detail=String(g["name"] | "Meldung");
  state.detail=detail.substring(0,30);
  state.page=0;
  Serial.printf("[TASTICPAGER] Alarm matched group %s (%s)\n",code.c_str(),state.title.c_str());
  break;
 }
}

void handleStatus(){
 JsonDocument d;
 d["wifiConnected"]=WiFi.status()==WL_CONNECTED;
 d["wifiIp"]=WiFi.status()==WL_CONNECTED?WiFi.localIP().toString():"";
 d["meshtasticEnabled"]=config["meshtastic"]["enabled"] | false;
 d["meshtasticConnected"]=meshtasticTcpConnected();
 d["meshtasticHost"]=String(config["meshtastic"]["host"] | "");
 d["lastMessage"]=lastMeshtasticText;
 d["lastMessageFrom"]=lastMeshtasticFrom;
 d["lastMessageAgeMs"]=lastMeshtasticAt?millis()-lastMeshtasticAt:0;
 d["alarmActive"]=state.alarm;
 d["alarmTitle"]=state.title;
 d["alarmDetail"]=state.detail;
 sendJson(200,d);
}

bool anySelectedGroup(){
 for(JsonObject g:config["groups"].as<JsonArray>()) if((g["enabled"]|false)&&(g["selected"]|false)) return true;
 return false;
}
void sendJson(int status,JsonDocument &doc){String s;serializeJson(doc,s);server.send(status,"application/json; charset=utf-8",s);}
void handleConfigGet(){sendJson(200,config);}
void handleConfigPost(){
 JsonDocument incoming;
 if(deserializeJson(incoming,server.arg("plain"))){server.send(400,"text/plain","Invalid JSON");return;}
 if(!incoming["groups"].is<JsonArray>()||incoming["groups"].as<JsonArray>().size()>32){server.send(400,"text/plain","groups must contain 0..32 entries");return;}
 config=incoming;saveConfig();configureMeshtasticFromConfig();sendJson(200,config);
}
void handleSimulate(){
 JsonDocument d;if(deserializeJson(d,server.arg("plain"))){server.send(400,"text/plain","Invalid JSON");return;}
 bool l=d["led"]|false,v=d["vibration"]|false,a=d["audio"]|false;
 setSimulationOutputs(l,v,a);state.alarm=l||v||a;
 state.title=state.alarm?"TESTALARM":"Kein Alarm";state.detail=state.alarm?"Dashboard-Simulation":"Bereit";saveConfig();
 JsonDocument out;out["ok"]=true;out["mode"]="simulation";sendJson(200,out);
}
void handleAck(){state.alarm=false;state.title="Quittiert";state.detail="Bereit";setSimulationOutputs(false,false,false);saveConfig();JsonDocument d;d["ok"]=true;sendJson(200,d);}
void drawDisplay(){
 display.clearBuffer();display.setFont(u8g2_font_6x10_tf);display.drawStr(0,9,"TASTIC PAGER");display.drawHLine(0,12,128);
 if(state.alarm){
  display.setFont(u8g2_font_7x14B_tf);display.drawStr(0,30,state.title.c_str());
  display.setFont(u8g2_font_6x10_tf);display.drawStr(0,44,state.detail.c_str());
 } else if(state.page==1){
  display.setFont(u8g2_font_6x10_tf);display.drawStr(0,25,"DASHBOARD IM WLAN");
  if(WiFi.status()==WL_CONNECTED){
   String line="IP: "+WiFi.localIP().toString();
   display.drawStr(0,42,line.c_str());
   display.drawStr(0,57,"Browser: IP eingeben");
  } else {
   display.drawStr(0,42,"WLAN wird gesucht...");
   display.drawStr(0,57,"Netz: TasticPager");
  }
 } else if(state.page==2){
  display.setFont(u8g2_font_6x10_tf);display.drawStr(0,24,"WLAN: TasticPager");
  display.drawStr(0,39,WiFi.status()==WL_CONNECTED?"Status: verbunden":"Status: offline");
  display.drawStr(0,55,meshtasticTcpConnected()?"Meshtastic: verbunden":"Meshtastic: getrennt");
 } else if(!anySelectedGroup()){
  display.setFont(u8g2_font_7x14B_tf);display.drawStr(0,31,"RUHEMODUS");
  display.setFont(u8g2_font_6x10_tf);display.drawStr(0,48,"Keine Schleife aktiv");
  display.drawStr(0,60,"LoRa-Funk bleibt aus");
 } else {
  display.setFont(u8g2_font_6x10_tf);display.drawStr(0,24,"MELDEGRUPPEN AKTIV");
  int y=37,n=0;
  for(JsonObject g:config["groups"].as<JsonArray>()){
   if((g["enabled"]|false)&&(g["selected"]|false)&&n<3){
    String line=String(g["shortName"]|"??")+" "+String(g["name"]|"");
    display.drawStr(0,y,line.substring(0,20).c_str());y+=11;n++;
   }
  }
 }
 display.sendBuffer();
}
void handlePrgButton(){
 bool down=digitalRead(TP_PIN_PRG)==LOW;
 if(down&&!prgWasDown){prgDownAt=millis();prgWasDown=true;}
 if(!down&&prgWasDown){if(millis()-prgDownAt<1200)state.page=(state.page+1)%3;prgWasDown=false;}
 // RST is hardware reset, not a readable second key. No fake dual-key shutdown.
}
void startWifiClient(){
 WiFi.mode(WIFI_STA);
 WiFi.persistent(false);
 WiFi.setAutoReconnect(true);

 String mac=WiFi.macAddress();
 mac.replace(":","");
 deviceHostname="tasticpager-"+mac.substring(mac.length()>6?mac.length()-6:0);
 WiFi.setHostname(deviceHostname.c_str());

 if(strlen(WIFI_SSID)==0){
  Serial.println("WLAN credentials missing. Create include/wifi_secrets.h.");
  return;
 }

 Serial.printf("Connecting to WLAN '%s'...\n",WIFI_SSID);
 WiFi.begin(WIFI_SSID,WIFI_PASSWORD);
 lastWifiAttempt=millis();
}

void maintainWifi(){
 if(strlen(WIFI_SSID)==0)return;

 if(WiFi.status()!=WL_CONNECTED){
  if(mdnsStarted){
   MDNS.end();
   mdnsStarted=false;
  }
  mdnsAttempted=false;
  wifiConnectionLogged=false;
  if(millis()-lastWifiAttempt>15000){
   lastWifiAttempt=millis();
   Serial.println("WLAN connection lost; reconnecting...");
   WiFi.reconnect();
  }
  return;
 }

 if(!wifiConnectionLogged){
  wifiConnectionLogged=true;
  Serial.printf("WLAN connected. IP: %s\n",WiFi.localIP().toString().c_str());
  Serial.printf("Dashboard URL: http://%s/\n",WiFi.localIP().toString().c_str());
 }

 if(!mdnsAttempted){
  mdnsAttempted=true;
  if(MDNS.begin(deviceHostname.c_str())){
   MDNS.addService("http","tcp",80);
   mdnsStarted=true;
   Serial.printf("mDNS URL: http://%s.local/\n",deviceHostname.c_str());
  } else {
   Serial.println("mDNS unavailable; use the IP address above.");
  }
 }
}
void setup(){
 Serial.begin(115200);pinMode(TP_PIN_PRG,INPUT_PULLUP);
 if(!LittleFS.begin(true))Serial.println("LittleFS mount failed");
 loadConfig();display.begin();display.setContrast(180);
 configureMeshtasticFromConfig();
 meshtasticTcpSetTextCallback(onMeshtasticText);

 startWifiClient();

 server.on("/",HTTP_GET,[]{if(LittleFS.exists("/index.html")){File f=LittleFS.open("/index.html","r");server.streamFile(f,"text/html");f.close();}else server.send(500,"text/plain","Run Upload Filesystem Image");});
 server.on("/api/config",HTTP_GET,handleConfigGet);server.on("/api/config",HTTP_POST,handleConfigPost);
 server.on("/api/status",HTTP_GET,handleStatus);
 server.on("/api/simulate",HTTP_POST,handleSimulate);server.on("/api/ack",HTTP_POST,handleAck);
 server.onNotFound([](){server.send(404,"text/plain","Not found");});server.begin();
 Serial.printf("%s dashboard server started in WLAN-client mode.\n",TP_BOARD_NAME);
 drawDisplay();
}

void loop(){
 maintainWifi();
 meshtasticTcpLoop();
 server.handleClient();
 handlePrgButton();
 if(millis()-lastDisplay>400){drawDisplay();lastDisplay=millis();}
 delay(2);
}

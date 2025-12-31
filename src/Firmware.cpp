// Identificación del dispositivo. Para que sea único, pongo en el nombre la fecha de fabricación.
#define DEVICE_ID "NODEMCU-20251229"
#define DEVICE_SSID "TOTEESPCFG20251229" // El SSID debe ser único, pongo la fecha de fabricación (29/12/2025) como GUID.

// Si se habilita el LEVEL_2, habilitar también en LEVEL_1

#define _TOTE_DEBUG_LEVEL_1_ON_ // Descomentar para mostrar info de debug de primer nivel por serial
// #define _TOTE_DEBUG_LEVEL_2_ON_   // Descomentar para mostrar info de debug de segundo nivel por serial

// Macros para facilitar la salida de información por el Serial.
#ifdef _TOTE_DEBUG_LEVEL_1_ON_
#define _TOTE_DEBUG_LEVEL_1_(type, text) \
	Serial.print("(");                   \
	Serial.print(millis());              \
	Serial.print(" millis)");            \
	Serial.print(" [");                  \
	Serial.print(type);                  \
	Serial.print("] ");                  \
	Serial.println(text);
#define _TOTE_DEBUG_LEVEL_1_VALUE_(type, text, value) \
	Serial.print("(");                                \
	Serial.print(millis());                           \
	Serial.print(" millis)");                         \
	Serial.print(" [");                               \
	Serial.print(type);                               \
	Serial.print("] ");                               \
	Serial.print(text);                               \
	Serial.println(value);
#else
#define _TOTE_DEBUG_LEVEL_1_(type, text) void();
#define _TOTE_DEBUG_LEVEL_1_VALUE_(type, text, value) void();
#endif

#ifdef _TOTE_DEBUG_LEVEL_2_ON_
#define _TOTE_DEBUG_LEVEL_2_(type, text) \
	Serial.print("(");                   \
	Serial.print(millis());              \
	Serial.print(" millis)");            \
	Serial.print(" [");                  \
	Serial.print(type);                  \
	Serial.print("] ");                  \
	Serial.println(text);
#define _TOTE_DEBUG_LEVEL_2_VALUE_(type, text, value) \
	Serial.print("(");                                \
	Serial.print(millis());                           \
	Serial.print(" millis)");                         \
	Serial.print(" [");                               \
	Serial.print(type);                               \
	Serial.print("] ");                               \
	Serial.print(text);                               \
	Serial.println(value);
#else
#define _TOTE_DEBUG_LEVEL_2_(type, text) void();
#define _TOTE_DEBUG_LEVEL_2_VALUE_(type, text, value) void();
#endif

// PINOUT de la placa ESP32-WROOM-32: https://www.luisllamas.es/esp32-detalles-hardware-pinout/
// Pines seguros: https://www.luisllamas.es/que-pines-puedo-usar-esp32/

// Configuración de los pines de ESP32
#define AP_CONF_PIN 4  // Para entrar en modo de selección del AP.
#define LED_WIFI_PIN 2 // Pin para el led que indica conexión con el AP (Builtin LED).

/*
	La conexión con el servidor MQTT pasa por una serie de estados: CHECK_LEDS,	WAIT_FOR_CONFIG,
	CONNECT_SSID y NORMAL_RUN, que son gestionados en la función 'loop()'.

	Cuando se inicia el dispositivo el estado es CHECK_LEDS. Su objetivo es realizar parpadeos con
	los leds que tenga conectado el dispositivo, con la idea de comprobar que no están fundidos. Este
	estado se mantiene durante CHECKLED_WINDOW milisegundos.

	Después pasa al estado WAIT_FOR_CONFIG. En este estado, el dispositivo permanece en el bucle de espera
	para dar posibilidad de pulsar AP_CONF_PIN. Este tiempo viene dado por el define CONFIG_WINDOW.
	El led parpadeará rápido mientras se esté en este estado. Si se pulsa AP_CONF_PIN, se emite un AP a
	cuya red debemos conectarnos y monta un servidor http para facilitar la configuración al AP verdadero.
	La IP de este servidor es 192.168.4.1 y nos podemos conectar con un móvil.

	Una vez configurado, el dispositivo se reinicia. Debemos esperar sin hacer nada a que pase de nuevo
	el periodo de configuración. Ahora se conecta al AP correcto, alcanzando el estado CONNECT_SSID, y si
	la conexión es correcta entra en el estado NORMAL_RUN. En este estado, el programa interactúa con el servidor
	MQTT. El temporizador 'myMQTTCheckConnectionStatusTimer' comprueba cada cierto tiempo si seguimos conectados
	al servidor MQTT mediante la llamada a una función de callback. En el caso que que esta conexión se haya
	caído, la  mencionada función de callback intenta reconectar con el sevidor MQTT.

	Comentar que cuando el dispositivo pierde la conexión con el AP, por ejemplo, debido a que éste se ha caido
	o un corte eléctrico, el código a través de 'myWiFiReconnectTimer' reintenta la reconexión. El estado se
	establece a CONNECT_SSID para que loop compruebe que puede reconectar con el AP.
 */

// Damos un margen de 2 segundos para que los leds parpadeen.
#define CHECKLED_WINDOW 2000UL

// Damos un margen de 10 segundos para pulsar el botón que lanza el portal de configuración.
#define CONFIG_WINDOW 10000UL

// Librerías del framework

#include <Arduino.h>
#include <time.h>
#include <WiFiManager.h>  // Levanta un AP para configurar la WiFi
#include <PubSubClient.h> // Cliente MQTT para comunicarse con el broker.

// Librerías clonadas desde Git.
#include "C:\Users\Antonio\OneDrive\Proyectos Electronica\Arduino\Librerias_desde_Git\Time\Time.cpp"

// Librerías propias. Se encuentran disponibles en https://github.com/MisLibrerias
#include "C:\Users\Antonio\OneDrive\Proyectos Electronica\Arduino\Mis_Librerias\ToteDebouncedBtn\ToteDebouncedBtn.cpp"
#include "C:\Users\Antonio\OneDrive\Proyectos Electronica\Arduino\Mis_Librerias\ToteBlinkOutputLed\ToteBlinkOutputLed.cpp"
#include "C:\Users\Antonio\OneDrive\Proyectos Electronica\Arduino\Mis_Librerias\ToteAsyncDelay\ToteAsyncDelay.cpp"
#include "C:\Users\Antonio\OneDrive\Proyectos Electronica\Arduino\Mis_Librerias\ToteAnalogSensor\ToteAnalogSensor.cpp"
#include "C:\Users\Antonio\OneDrive\Proyectos Electronica\Arduino\Mis_Librerias\ToteESPMillisDelay\ToteESPMillisDelay.cpp"

/************************************
 * PROTOTIPO DE FUNCIONES           *
 ************************************/

void checkLeds(void);
void doWaitForConfig(void);
void doConnectSSID(void);
void doNormalRun(void);
boolean checkWiFi(void);
void firstRun(void);
void mqttReconnect();
void mqttCallback(char *topic, byte *payload, unsigned int length);
void mqttCheckConnectionStatusCallback(void);
void sendTimerState(boolean theState);
void sendPowerOnStatusCallback(void);
void sendTestResponse(void);
void wifiCheckSignalStrengthCallback(void);
void refheshNoderedDashboardsCallback(void);

/********************************
 * OBJETOS Y VARIABLES GLOBALES *
 ********************************/

unsigned int initialMillis; // Almacena los milis desde el inicio del programa.
long wifiSignal = 0;		// Almacena la intensidad de la señal Wifi recibida (RSSI) en dBm (Actualizada en loop)

// Credenciales de acceso al AP de configuración.
const char *SSID = DEVICE_SSID;
const char *PASS = "DarthVader*1";

#define WIFI_CHECK_RECONNECTION_INTERVAL 5000UL // Intervalo para reintentar conexión WiFi si se pierde.

// Muy importante. https://pubsubclient.knolleary.net/api.html#configoptions
#define MAX_MQTT_CHARS 100 // longitud de los arrays para procesar mensajes MQTT.

char mqttLastStateOpTxt[MAX_MQTT_CHARS]; // Almacena mensaje sobre la última operación con el servidor MQTT.

const char *MQTT_SERVER = "192.168.1.200";			  // IP del servidor MQTT
#define MQTT_CHECK_CONNECTION_STATUS_INTERVAL 10000UL // Si se pierde la conexión con el servidor MQTT se reintentará pasado este tiempo.

const char *mqttClientID = DEVICE_ID; // El id debe ser único, pongo la fecha de fabricación como GUID.

// Instancio objeto WiFiManager que permitirá mostrar el portal de configuración de acceso al AP.
WiFiManager myWiFiManager;

// Instancio objeto  auxiliar para PubSubClient
WiFiClient myWiFiClient;

// Instancio objeto para protocolo MQTT.
PubSubClient myMqttClient(myWiFiClient);

// Instancio un objeto ToteDebounceBtn para quitar el rebote al switch AP_CONF_PIN.
ToteDebouncedBtn myAPConfigSwitchBtn = ToteDebouncedBtn(AP_CONF_PIN, NULL);

// Sirve para indicar el estado en el que se encuentra el dispositivo en 'loop()'
enum LOOP_RUN_MODE
{
	CHECK_LEDS,
	WAIT_FOR_CONFIG,
	CONNECT_SSID,
	NORMAL_RUN
};

// Modo actual de funcionamiento del programa en la función 'loop()'
int myLoopRunMode;

// Instancio un objeto BlinkOutputLed que indica el estado de la conexión con el AP.
ToteBlinkOutputLed myWiFiLed(100UL, LED_WIFI_PIN, ToteBlinkOutputLed::FINITE_BLINK, NULL); // Será obligatorio llamar a su método 'init' en 'setup'.

// Temporizador de indicará cuando hay que testear la conexión con el servidor MQTT.
ToteAsyncDelay myMQTTCheckConnectionStatusTimer(MQTT_CHECK_CONNECTION_STATUS_INTERVAL, mqttCheckConnectionStatusCallback);

// Temporizador que indicará cuando hay que reintentar reconexión WiFi cuando está se ha caído.
ToteAsyncDelay myWiFiReconnectTimer(WIFI_CHECK_RECONNECTION_INTERVAL, NULL); // Sin callback.

// Indica si se ha recibido hora desde el topic de NodeRed.
bool isValidTime = false;
time_t theTime;

#define DASHBOARD_REFRESH_INTERVAL 2500UL // Tiempo (en ms) para refrescar el Dashboard de Node-Red.
#define WIFI_CHECK_SIGNAL_STRENGTH 5000UL // Tiempo (en ms) para medir la señal de la Wifi.

// Este temporizador mide la intensidad de la señal WiFi.
ToteAsyncDelay myWiFiCheckSignalStrength(WIFI_CHECK_SIGNAL_STRENGTH, wifiCheckSignalStrengthCallback);

// Temporizador para actualizar los objetos de los Dashboards.
ToteAsyncDelay myNodeRedDashboardRefreshTimer(DASHBOARD_REFRESH_INTERVAL, refheshNoderedDashboardsCallback);

/*********************************************************
 * FIN DE LA DECLARACIÓN DE OBJETOS Y VARIABLES GLOBALES *
 *********************************************************/

void setup()
{

#if defined(_TOTE_DEBUG_LEVEL_1_ON_) || defined(_TOTE_DEBUG_LEVEL_2_ON_)
	// Configuramos la conexión serie
	Serial.begin(115200);
#endif

	_TOTE_DEBUG_LEVEL_1_("setup()", "Iniciando el dispositivo...");

	WiFi.begin();

	// Inicialización del objeto MQTT
	myMqttClient.setServer(MQTT_SERVER, 1883);
	myMqttClient.setCallback(mqttCallback);

	// Inicializamos el objeto que gestiona el LED WiFi.
	myWiFiLed.init();

	// Inicializamos el objeto que gestiona el botón para entrar en modo de configuración de AP.
	myAPConfigSwitchBtn.init(INPUT_PULLDOWN); // Activo con resistencia de pull-down interna.

	// Limpiamos un poco la ventana del monitor serie.
	_TOTE_DEBUG_LEVEL_1_("setup()", "--------------------------------------------------------------------------");
	_TOTE_DEBUG_LEVEL_1_("setup()", "              INICIANDO LA EJECUCION DEL CODIGO");
	_TOTE_DEBUG_LEVEL_1_("setup()", "--------------------------------------------------------------------------");

	// Activo el parpadeo de los led, para comprobar que no están fundidos.
	myWiFiLed.setBlinkType(ToteBlinkOutputLed::INFINITE_BLINK);
	myWiFiLed.ledON();

	// Entramos en loop() en modo de chequeo de leds.
	myLoopRunMode = LOOP_RUN_MODE::CHECK_LEDS;

	// Iniciamos el temporizador
	initialMillis = millis();

	_TOTE_DEBUG_LEVEL_1_("setup", "Entrando en loop()");
}

void loop()
{
	switch (myLoopRunMode)
	{
	case CHECK_LEDS:
		checkLeds();
		break;

	case WAIT_FOR_CONFIG:
		doWaitForConfig();
		break;

	case CONNECT_SSID:
		doConnectSSID();
		break;

	case NORMAL_RUN:
		doNormalRun();
		break;
	}

	// Actualizo objetos que lo necesitan en cada iteración del loop().
	myWiFiLed.check();

	// Compruebo si se ha pulsado el botón. Como este es un código de ejemplo, cada vez que se pulsa el botón
	// se envía un comando o mensaje por MQTT.
	if (myAPConfigSwitchBtn.check())
	{
		_TOTE_DEBUG_LEVEL_1_("doWaitForConfig", "Se ha pulsado el boton de comando.");

		// TODO: Aquí podría enviar comando mqtt para notificar la pulsación del botón.
	}
}

void checkLeds(void)
{
	// Esta función realiza una simple espera para dar tiempo a que parpadeen varias veces los leds.
	if (initialMillis + CHECKLED_WINDOW > millis())
		return; // Me quedo en checkLeds sin avanzar durante CHECKLED_WINDOW segundos

	// Cuando llegue aquí es porque ya han pasado el tiempo de parpadeo.
	// Apago los leds.
	myWiFiLed.ledOFF();

	_TOTE_DEBUG_LEVEL_1_("checkLeds", "Comprobacion finalizada. Entrando en ventana de configuracion de AP.");

	// Iniciamos el temporizador para el siguiente estado.
	initialMillis = millis();

	// Pongo el led Wifi a parpadear.
	myWiFiLed.setBlinkType(ToteBlinkOutputLed::INFINITE_BLINK);
	myWiFiLed.ledON();

	// Pasamos al siguiente estado.
	myLoopRunMode = LOOP_RUN_MODE::WAIT_FOR_CONFIG;
}

void doWaitForConfig(void)
{
	// Ventana de lanzamiento del portal de configuración.
	// Compruebo si se ha pulsado el botón o si la WiFi está desconectada.
	if (myAPConfigSwitchBtn.check())
	{
		_TOTE_DEBUG_LEVEL_1_("doWaitForConfig", "Se ha pulsado el boton para lanzar el portal de configuracion.");

		// Se ha pulsado. Invocamos al portal de configuración
		// Creamos el AP con la siguiente configuración.
		myWiFiManager.startConfigPortal(SSID, PASS);

		// Mientras el ESP está en modo AP, nos conectamos a él con un navegador en la IP 192.168.4.1,
		// configuramos la WIFI, la guardamos y reiniciamos el dispositivo para que se conecte al AP deseado,
		// ya sin pulsar el botón de configuración

		// Cambiamos el modo de ejecución.
		myLoopRunMode = LOOP_RUN_MODE::NORMAL_RUN;

		// Congelo la animación del led y lo apago ya que se ha terminado el proceso de configuración con el AP.
		myWiFiLed.setBlinkType(ToteBlinkOutputLed::NO_BLINK);
		myWiFiLed.ledOFF();

		// Salimos.
		return;
	}

	// Compruebo si ha terminado el periodo de configuración en cuyo caso cambiamos el modo de ejecución.
	if (initialMillis + CONFIG_WINDOW < millis())
	{
		_TOTE_DEBUG_LEVEL_1_("doWaitForConfig", "Se ha acabado el tiempo de espera para lanzar el portal de configuracion");

		// Congelo la animación del led y lo apago ya que se ha terminado el proceso de configuración con el AP y Thingerio.
		myWiFiLed.setBlinkType(ToteBlinkOutputLed::NO_BLINK);
		myWiFiLed.ledOFF();

		// Cambiamos el modo de ejecución.
		myLoopRunMode = LOOP_RUN_MODE::CONNECT_SSID;
	}
}

void doConnectSSID(void)
{
	// Compruebo si la WiFi sigue conectada
	if (checkWiFi())
	{
		// Cambiamos el modo de ejecución.
		myLoopRunMode = LOOP_RUN_MODE::NORMAL_RUN;

		_TOTE_DEBUG_LEVEL_1_VALUE_("doConnectSSID", "Conectado a la WiFi con la IP: ", WiFi.localIP());
	}
}

void doNormalRun(void)
{
	// Esta función contiene los procedimientos que deben llamarse en cada iteración del loop() cuando la Wifi funciona y está conectada.
	// El el resto del loop() pongo las acciones que debe ejecutarse siempre.

	// Comprobación de que el AP esté OK.
	if (checkWiFi())
	{
		// AQUÍ HAY QUE PONER LAS LLAMADAS A UPDATE PARA LOS OBJETOS QUE NECESITAN DE CONECTIVIDAD A LA RED
		// EL RESTO PUEDE PONERSE EN EL PROPIO LOOP.

		// Compruebo que el cliente de publicación/subscripción de MQTT está conectado.
		myMQTTCheckConnectionStatusTimer.check();

		// Obligatorio para que se procesen los mensajes
		myMqttClient.loop();

		// Compruebo si se ha cumplido el intervalo para medir la intensidad de la señal WiFi.
		myWiFiCheckSignalStrength.check();

		// Compruebo si es el momento de refrescar el Dashboard de Node-Red.
		myNodeRedDashboardRefreshTimer.check();
	}
}

boolean checkWiFi(void)
{
	// Compruebo si la WiFi sigue conectada
	if (!WiFi.isConnected())
	{
		// Tenemos un problema. Se ha caído la conexión con el AP y el código intentará reconectar a cada momento.
		// Eso no es bueno, así que ponemos un temporizador para que el reintento sea cada cierto tiempo.
		if (!myWiFiReconnectTimer.check())
		{
			// Aún no ha pasado el tiempo para reintentar la conexión.
			return false;
		}

		_TOTE_DEBUG_LEVEL_1_("doNormalRun", "WiFi desconectada. Reintentando conexión...");

		// Pongo el led a parpadear para indicar que se ha caido el AP.
		myWiFiLed.setBlinkType(ToteBlinkOutputLed::INFINITE_BLINK);
		myWiFiLed.ledON();

		// Fuerzo la reconexión.
		WiFi.reconnect();

		// Cambiamos el modo de ejecución para que compruebe la conexión.
		myLoopRunMode = LOOP_RUN_MODE::CONNECT_SSID;

		// Indico que la WIFI se ha caido o no conecta.
		return false;
	}
	else
	{
		// Está conectada. Dejo el led Wifi encendido.
		myWiFiLed.setBlinkType(ToteBlinkOutputLed::NO_BLINK);
		myWiFiLed.ledON();

		// Indico que la WIFI está OK.
		return true;
	}
}

void mqttReconnect()
{
	_TOTE_DEBUG_LEVEL_1_("mqttReconnect", "Intentando reconectar con servidor MQTT...");

	// Intento la conexión.		// Attempt to connect
	if (myMqttClient.connect(mqttClientID))
	{
		_TOTE_DEBUG_LEVEL_1_("mqttReconnect", "Conectado al servidor MQTT!!!");

		// Una vez conectado nos volvemos a subscribir a los topics de interés.
		myMqttClient.subscribe("casa/time_source");

		// TODO: subscribirse a algún topic enviado desde HA.
		// myMqttClient.subscribe("casa/" DEVICE_ID "/timer_enabled");
		// myMqttClient.subscribe("casa/" DEVICE_ID "/timer_initial_hours");
		// myMqttClient.subscribe("casa/" DEVICE_ID "/timer_initial_minutes");
		// myMqttClient.subscribe("casa/" DEVICE_ID "/timer_duration");
		// myMqttClient.subscribe("casa/" DEVICE_ID "/masterSwitch");
	}
	else
	{
		_TOTE_DEBUG_LEVEL_1_("mqttReconnect", "Error al conectar al servidor MQTT");
	}
}

void mqttCallback(char *topic, byte *payload, unsigned int length)
{
	// Array para procesar el payload.
	static char mqttPayload[MAX_MQTT_CHARS];

	unsigned int i;
	for (i = 0; i < length && i < MAX_MQTT_CHARS - 1; i++)
	{
		mqttPayload[i] = (char)payload[i];
	}

	mqttPayload[i] = '\0';

	_TOTE_DEBUG_LEVEL_2_VALUE_("mqttCallback", "Ha llegado un mensaje para el topic: ", topic);
	_TOTE_DEBUG_LEVEL_2_VALUE_("mqttCallback", "con el valor: ", mqttPayload);
	_TOTE_DEBUG_LEVEL_2_VALUE_("mqttCallback", "y longitud : ", length);

	/**********************************
	 *  PROCESADO DE LOS MENSAJES MQTT *
	 ***********************************/

	// casa/time_source
	if (strcmp(topic, "casa/time_source") == 0)
	{
		_TOTE_DEBUG_LEVEL_1_("mqttCallback", "Detectado topic casa/time_source");

		// Convierto topic a UnixEpoch
		theTime = atol(mqttPayload);

		_TOTE_DEBUG_LEVEL_2_VALUE_("mqttCallback", "theTime: ", theTime);

		_TOTE_DEBUG_LEVEL_2_VALUE_("mqttCallback", "day: ", day(theTime));
		_TOTE_DEBUG_LEVEL_2_VALUE_("mqttCallback", "month: ", month(theTime));
		_TOTE_DEBUG_LEVEL_2_VALUE_("mqttCallback", "year: ", year(theTime));
		_TOTE_DEBUG_LEVEL_2_VALUE_("mqttCallback", "hour: ", hour(theTime));
		_TOTE_DEBUG_LEVEL_2_VALUE_("mqttCallback", "minute: ", minute(theTime));
		_TOTE_DEBUG_LEVEL_2_VALUE_("mqttCallback", "Second: ", second(theTime));

		// Indico que la hora ya es válida.
		isValidTime = true;

		// Salimos.
		return;
	}

	// casa/DEVICE_ID/timer_enabled
	if (strcmp(topic, "casa/" DEVICE_ID "/timer_enabled") == 0)
	{
		// TODO: Poner aquí procesamiento para el tópico enviado desde HA.
		_TOTE_DEBUG_LEVEL_1_("mqttCallback", "Detectado topic casa/" DEVICE_ID "/timer_enabled");

		// Salimos.
		return;
	}
}

void mqttCheckConnectionStatusCallback(void)
{
	// Si el estado es diferente a 0 (conexión correcta) fuerzo la reconexión.
	// Ver 'mqttGetState' para valores de retorno.
	if (!myMqttClient.connected())
	{
		_TOTE_DEBUG_LEVEL_1_("mqttCheckConnectionStatusCallback", "Intentando reconectar con servidor MQTT.");

		// Fuerzo la reconexión.
		mqttReconnect();

		// Hasta la próxima.
		return;
	}

	// Consulto el estado de la última operación con el servidor MQTT.
	int status = myMqttClient.state();

	switch (status)
	{
	case -4:
		_TOTE_DEBUG_LEVEL_2_("mqttGetState", "Mensaje de la ultima operacion con el servidor MQTT: MQTT_CONNECTION_TIMEOUT - the server didn't respond within the keepalive time.");
		strcpy(mqttLastStateOpTxt, "MQTT_CONNECTION_TIMEOUT");
		break;

	case -3:
		_TOTE_DEBUG_LEVEL_2_("mqttGetState", "Mensaje de la ultima operacion con el servidor MQTT: MQTT_CONNECTION_LOST - the network connection was broken.");
		strcpy(mqttLastStateOpTxt, "MQTT_CONNECTION_LOST");
		break;

	case -2:
		_TOTE_DEBUG_LEVEL_2_("mqttGetState", "Mensaje de la ultima operacion con el servidor MQTT: MQTT_CONNECT_FAILED - the network connection failed.");
		strcpy(mqttLastStateOpTxt, "MQTT_CONNECT_FAILED");
		break;

	case -1:
		_TOTE_DEBUG_LEVEL_2_("mqttGetState", "Mensaje de la ultima operacion con el servidor MQTT: MQTT_DISCONNECTED - the client is disconnected cleanly.");
		strcpy(mqttLastStateOpTxt, "MQTT_DISCONNECTED");
		break;

	case 0:
		_TOTE_DEBUG_LEVEL_2_("mqttGetState", "Mensaje de la ultima operacion con el servidor MQTT: MQTT_CONNECTED - the client is connected.");
		strcpy(mqttLastStateOpTxt, "MQTT_CONNECTED");
		break;

	case 1:
		_TOTE_DEBUG_LEVEL_2_("mqttGetState", "Mensaje de la ultima operacion con el servidor MQTT: MQTT_CONNECT_BAD_PROTOCOL - the server doesn't support the requested version of MQTT.");
		strcpy(mqttLastStateOpTxt, "MQTT_CONNECT_BAD_PROTOCOL");
		break;

	case 2:
		_TOTE_DEBUG_LEVEL_2_("mqttGetState", "Mensaje de la ultima operacion con el servidor MQTT: MQTT_CONNECT_BAD_CLIENT_ID - the server rejected the client identifier.");
		strcpy(mqttLastStateOpTxt, "MQTT_CONNECT_BAD_CLIENT_ID");
		break;

	case 3:
		_TOTE_DEBUG_LEVEL_2_("mqttGetState", "Mensaje de la ultima operacion con el servidor MQTT: MQTT_CONNECT_UNAVAILABLE - the server was unable to accept the connection.");
		strcpy(mqttLastStateOpTxt, "MQTT_CONNECT_UNAVAILABLE");
		break;

	case 4:
		_TOTE_DEBUG_LEVEL_2_("mqttGetState", "Mensaje de la ultima operacion con el servidor MQTT: MQTT_CONNECT_BAD_CREDENTIALS - the username / password were rejected.");
		strcpy(mqttLastStateOpTxt, "MQTT_CONNECT_BAD_CREDENTIALS");
		break;

	case 5:
		_TOTE_DEBUG_LEVEL_2_("mqttGetState", "Mensaje de la ultima operacion con el servidor MQTT: MQTT_CONNECT_UNAUTHORIZED - the client was not authorized to connect.");
		strcpy(mqttLastStateOpTxt, "MQTT_CONNECT_UNAUTHORIZED");
		break;
	}
}

void sendTestResponse(void)
{
	// Array para construir el mensaje a enviar.
	static char mqttMsg[MAX_MQTT_CHARS];

	_TOTE_DEBUG_LEVEL_1_("sendTestResponse", "Entrando en funcion de testing. Envio mensaje con la hora actualizada.");

	if (isValidTime)
	{
		// Formateo la fecha.
		sprintf(mqttMsg, "Respuesta del test: %s: La fecha es %02d/%02d/%04d  %02d:%02d:%02d", mqttClientID, day(theTime), month(theTime), year(theTime), hour(theTime), minute(theTime), second(theTime));

		// Envío mensaje.
		myMqttClient.publish("casa/" DEVICE_ID "/test_refresh", mqttMsg);
	}
	else
	{
		// Envío mensaje.
		myMqttClient.publish("casa/" DEVICE_ID "/test_refresh", "La fecha y hora aun no son correctas");
	}
}

void wifiCheckSignalStrengthCallback(void)
{
	// Leo el valor de la intensidad de la señal WiFi
	wifiSignal = WiFi.RSSI();

	_TOTE_DEBUG_LEVEL_2_VALUE_("wifiCheckSignalStrengthCallback", "La intensidad de la WiFI en dBm es: ", wifiSignal);
}

void refheshNoderedDashboardsCallback(void)
{
	// Array para construir el mensaje a enviar.
	static char mqttMsg[MAX_MQTT_CHARS];

	_TOTE_DEBUG_LEVEL_1_("refheshNoderedDashboardsCallback", "Refrescando Dashboard de Node-Red.");

	// Actualizo campo "mqtt ID" del Dashboard.
	sprintf(mqttMsg, "Dispositivo: %s", mqttClientID);
	myMqttClient.publish("casa/" DEVICE_ID "/mqtt_ID_refresh", mqttMsg);

	// Actualizo campo "mqtt Last Op" del Dashboard
	sprintf(mqttMsg, "Last MQTT op: %s", mqttLastStateOpTxt);
	myMqttClient.publish("casa/" DEVICE_ID "/mqtt_Last_Op_refresh", mqttMsg);

	// Actualizo campo "WiFi Signal" del Dashboard
	sprintf(mqttMsg, "WiFi Signal: %ld dBm", wifiSignal);
	myMqttClient.publish("casa/" DEVICE_ID "/wifi_signal_refresh", mqttMsg);
}

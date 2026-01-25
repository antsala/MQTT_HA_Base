// Si se habilita el LEVEL_2, habilitar también en LEVEL_1.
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

// Incluyo el archivo de configuración
#include "Configuration.h"

// PINOUT de la placa ESP32-WROOM-32: https://www.luisllamas.es/esp32-detalles-hardware-pinout/
// Pines seguros: https://www.luisllamas.es/que-pines-puedo-usar-esp32/

// Configuración de los pines de ESP32
#define AP_CONF_PIN 4	  // Para entrar en modo de selección del AP.
#define LED_WIFI_PIN 2	  // Pin para el led que indica conexión con el AP (Builtin LED).
#define LED_SWITCH_PIN 18 // Pin para el led que se encenderá o apagará desde Home Assistant.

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

	Interacción con Home Assistant.

	Esta app de demostración envia un mensaje MQTT al servicio MQTT de Home Assistant cada vez que se pulsa el
	botón conectado a AP_CONF_PIN. El topic es: casa/DEVICE_SSID_CONF/contador. Como payload se envía un el valor
	de la varible 'contador' que se incrementa en cada pulsación del botón.

	Para que Home Assistant pueda recibir este mensaje, es necesario crear un sensor MQTT en el fichero
	de configuración '/config/mqtt.yaml' con el siguiente contenido:

	sensor:
	  - name: "Contador TOTEESP32"
		unique_id: contador_toteesp32
		state_topic: "casa/TOTEESPCFG20251229/contador"
		value_template: "{{ value | int }}"
		unit_of_measurement: "pulsaciones"
		state_class: total_increasing

	Una vez creado el sensor, es posible incluirlo en un dashboard de Home Assistant para visualizar el número
	de pulsaciones del botón. Para ello agregamos una tarjeta de tipo 'Entitiy' y seleccionamos el sensor creado.

	Para el camino de vuelta, vamos a suscribirnos a topics enviados desde Home Assistant al ESP32. En este caso
	incluiremos en el dashboard un switch que encenderá o apagará un led conectado al ESP32. El topic que enviaremos
	desde Home Assistant será: casa/DEVICE_SSID_CONF/masterSwitch. El payload será 'ON' o 'OFF' según se encienda
	o apague el switch en el dashboard.

	Para que Home Assistant no "asuma" que el comando llegó, sino que espere a que la placa le conteste,
	debes asegurar que en tu mqtt.yaml el parámetro 'optimistic' sea false (es el valor por defecto, pero es bueno
	saber cómo funciona).

	Si la placa no envía el mensaje de vuelta al 'state_topic', el botón en la interfaz de HA se moverá a "ON" y
	a los dos segundos volverá a "OFF" por sí solo (porque no recibió el acuse).

	Configuración en Home Assistant (mqtt.yaml)
	-------------------------------------------

	Dado que quieres un switch con acuse de recibo, lo ideal es usar el topic que mencionas para el comando y
	añadir un sub-topic (por ejemplo /state) para que la placa confirme.

	Modifica tu mqtt.yaml así:

	switch:
	  - name: "Master Switch ESP32"
		unique_id: master_switch_esp32
		state_topic: "casa/DEVICE_SSID_CONF/masterSwitch/state" # La placa escribe aquí
		command_topic: "casa/DEVICE_SSID_CONF/masterSwitch"     # HA escribe aquí
		payload_on: "ON"
		payload_off: "OFF"
		state_on: "ON"
		state_off: "OFF"
		qos: 1
		optimistic: false

	Nota: A veces puede desincronizarse el estado del switch en HA con el estado real del led en la placa.
	Por ejemplo, si la placa se reinicia o pierde la conexión con el broker MQTT. Para evitar esto, enviamos
	de forma periódica el estado a traves de la función 'sendStatusSyncCallback'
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
void sendStatusSyncCallback(void);

/********************************
 * OBJETOS Y VARIABLES GLOBALES *
 ********************************/

unsigned int initialMillis; // Almacena los milis desde el inicio del programa.
long wifiSignal = 0;		// Almacena la intensidad de la señal Wifi recibida (RSSI) en dBm (Actualizada en loop)

// Credenciales de acceso al AP de configuración.
const char *SSID = DEVICE_SSID_CONF;
const char *PASS = DEVICE_PASS_CONF;

#define WIFI_CHECK_RECONNECTION_INTERVAL 5000UL // Intervalo para reintentar conexión WiFi si se pierde.

#define STATUS_SYNC_INTERVAL 60000UL // Intervalo para enviar refresco de estado de dispositivos conectados al servidor MQTT.

// Muy importante. https://pubsubclient.knolleary.net/api.html#configoptions
// Opciones de configuración en PubSubClient.h para ajustar tamaño de paquetes, keepalive, versión MQTT,
// tamaño de transferencia y timeouts de red. Valores por defecto: paquete máx. 128 bytes, keepalive 15 s,
// MQTT 3.1.1, tamaño de transferencia sin límite definido, timeout de socket 15 s.
#define MAX_MQTT_CHARS 100 // longitud de los arrays para procesar mensajes MQTT.

char mqttLastStateOpTxt[MAX_MQTT_CHARS]; // Almacena mensaje sobre la última operación con el servidor MQTT.

const char *MQTT_SERVER = MQTT_SERVER_IP_CONF;		  // IP del servidor MQTT
const char *MQTT_USER = MQTT_USERNAME_CONF;			  // Usuario para conexión al servidor MQTT
const char *MQTT_PASSWORD = MQTT_PASSWORD_CONF;		  // Password para conexión al servidor MQTT
#define MQTT_CHECK_CONNECTION_STATUS_INTERVAL 10000UL // Si se pierde la conexión con el servidor MQTT se reintentará pasado este tiempo.

const char *mqttClientID = DEVICE_ID_CONF; // El id debe ser único, pongo la fecha de fabricación como GUID.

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

// Temporizador que indicará cuando hay que reintentar reconexión WiFi cuando esta se ha caído.
ToteAsyncDelay myWiFiReconnectTimer(WIFI_CHECK_RECONNECTION_INTERVAL, NULL); // Sin callback.

// Tiempo (en ms) para medir la señal de la Wifi.
#define WIFI_CHECK_SIGNAL_STRENGTH 5000UL

// Este temporizador mide la intensidad de la señal WiFi.
ToteAsyncDelay myWiFiCheckSignalStrength(WIFI_CHECK_SIGNAL_STRENGTH, wifiCheckSignalStrengthCallback);

// Temporizador para enviar el estado de los dispositivos conectados al servidor MQTT.
ToteAsyncDelay myStatusSyncTimer(STATUS_SYNC_INTERVAL, sendStatusSyncCallback);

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

	// Inicializamos el pin del led que se controlará desde Home Assistant.
	pinMode(LED_SWITCH_PIN, OUTPUT);

	// Inicializamos el objeto que gestiona el LED WiFi.
	myWiFiLed.init();

	// Inicializamos el objeto que gestiona el botón para entrar en modo de configuración de AP.
	myAPConfigSwitchBtn.init(INPUT_PULLDOWN); // Activo con resistencia de pull-down interna.

	// Limpiamos un poco la ventana del monitor serie.
	_TOTE_DEBUG_LEVEL_1_("setup()", "--------------------------------------------------------------------------");
	_TOTE_DEBUG_LEVEL_1_("setup()", "              INICIANDO LA EJECUCION DEL CODIGO");
	_TOTE_DEBUG_LEVEL_1_("setup()", "--------------------------------------------------------------------------");

	// Activo el parpadeo de los leds, para comprobar que no están fundidos.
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
	myStatusSyncTimer.check();

	// Compruebo si se ha pulsado el botón. Como este es un código de ejemplo, cada vez que se pulsa el botón
	// se envía un comando o mensaje por MQTT.
	if (myAPConfigSwitchBtn.check())
	{
		_TOTE_DEBUG_LEVEL_1_("doWaitForConfig", "Se ha pulsado el boton de comando.");

		// TODO: Aquí podría enviar comando mqtt para notificar la pulsación del botón.
		sendTestResponse();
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

	_TOTE_DEBUG_LEVEL_1_("checkLeds", "Comprobacion de leds finalizada.");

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
	_TOTE_DEBUG_LEVEL_1_("doWaitForConfig", "Ventana de configuracion de AP.");

	// Compruebo si se ha pulsado el botón o si la WiFi está desconectada.
	if (myAPConfigSwitchBtn.check())
	{
		_TOTE_DEBUG_LEVEL_1_("doWaitForConfig", "Se ha pulsado el boton para lanzar el portal de configuracion.");

		// Invocamos al portal de configuración. Creamos el AP con la siguiente configuración.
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
	// Esta función contiene los procedimientos que deben llamarse en cada iteración del loop() cuando la Wifi
	// funciona y está conectada. En el resto del loop() pongo las acciones que debe ejecutarse siempre.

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

	// Intento la conexión.
	if (myMqttClient.connect(mqttClientID, MQTT_USER, MQTT_PASSWORD))
	{
		_TOTE_DEBUG_LEVEL_1_("mqttReconnect", "Conectado al servidor MQTT!!!");

		// Una vez conectado nos volvemos a subscribir a los topics de interés enviados desde Home Assistant.
		myMqttClient.subscribe("casa/" DEVICE_ID_CONF "/masterSwitch");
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

	// casa/DEVICE_SSID_CONF/masterSwitch (topic enviado desde HA para encender el led)
	if (strcmp(topic, "casa/" DEVICE_ID_CONF "/masterSwitch") == 0)
	{
		// TODO: Poner aquí procesamiento para el tópico enviado desde HA.
		_TOTE_DEBUG_LEVEL_1_("mqttCallback", "Detectado topic casa/" DEVICE_ID_CONF "/masterSwitch");

		// Leo el payload para encender o apagar el led.
		if (strcmp(mqttPayload, "ON") == 0)
		{
			_TOTE_DEBUG_LEVEL_1_("mqttCallback", "Comando para encender el led recibido.");

			// Enciendo el led.
			digitalWrite(LED_SWITCH_PIN, HIGH);

			// Envío acuse de recibo a HA.
			myMqttClient.publish("casa/" DEVICE_ID_CONF "/masterSwitch/state", "ON", true);
		}
		else if (strcmp(mqttPayload, "OFF") == 0)
		{
			_TOTE_DEBUG_LEVEL_1_("mqttCallback", "Comando para apagar el led recibido.");

			// Apago el led.
			digitalWrite(LED_SWITCH_PIN, LOW);

			// Envío acuse de recibo a HA.
			myMqttClient.publish("casa/" DEVICE_ID_CONF "/masterSwitch/state", "OFF", true);
		}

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

	// Variable estática para probar el envío del tópico.
	static int contador = 0;

	// Convierto a string el contador y lo incremento.
	sprintf(mqttMsg, "%d", contador++);

	_TOTE_DEBUG_LEVEL_1_("sendTestResponse", "Entrando en funcion de testing");
	_TOTE_DEBUG_LEVEL_1_VALUE_("sendTestResponse", "Topic: ", "casa/" DEVICE_ID_CONF "/contador");
	_TOTE_DEBUG_LEVEL_1_VALUE_("sendTestResponse", "Payload: ", mqttMsg);

	// Envío mensaje.
	myMqttClient.publish("casa/" DEVICE_ID_CONF "/contador", mqttMsg);
}

void wifiCheckSignalStrengthCallback(void)
{
	// Leo el valor de la intensidad de la señal WiFi
	wifiSignal = WiFi.RSSI();

	_TOTE_DEBUG_LEVEL_2_VALUE_("wifiCheckSignalStrengthCallback", "La intensidad de la WiFI en dBm es: ", wifiSignal);
}

void sendStatusSyncCallback(void)
{
	// Aquí se envía el estado de los dispositivos conectados al servidor MQTT.

	_TOTE_DEBUG_LEVEL_1_("sendStatusSyncCallback", "Enviando refresco de estado de dispositivos al servidor MQTT.");

	// Envío el estado del led controlado desde Home Assistant.
	if (digitalRead(LED_SWITCH_PIN) == HIGH)
	{
		myMqttClient.publish("casa/" DEVICE_ID_CONF "/masterSwitch/state", "ON", true);
	}
	else
	{
		myMqttClient.publish("casa/" DEVICE_ID_CONF "/masterSwitch/state", "OFF", true);
	}
}
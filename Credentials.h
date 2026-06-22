#ifndef Credentials_h
#define Credentials_h
#include "Arduino.h"
#include "Encrypt.h" 

// Configuración de red
extern const char* ssid;        // SSID de la red WiFi
extern const char* pass;        // Contraseña de la red WiFi (cambiada de password a pass)

// Configuración del servidor
//extern char* server_ip;         // Dirección IP del servidor
extern const uint16_t target_server_port; // Puerto del servidor


String DataBase ="IOT"; //Nombre de la base de datos

String  user      = getMySQLUser();       // MySQL user login username
String  password  = getMySQLPass();       // MySQL user login password

String  userCart = getcartelesUser();       // Cartel user login username
String  passCart  = getcartelesPassword();   // Cartel user login password

//cartelesHos


#endif    //Credentials_h

// variables para el pago con MercadoPago
String Serials="202507260001"; //Numero de serie del dispositivo Deesarrollo SyS
//String Serials="98765432"; //Numero de serie del dispositivo Deesarrollo LEC
String sPetrolera="YPF";    //Bandera de la petrolera
int site=0;                 //Defino del codigo de cliente, APIES, PBL
String pos_1="";            //Numero de pos o caja de QR_1
String pos_2="";            //Numero de pos o caja de QR_2
String out_1="";            //Numero de rele que se relaciona con el QR esto es para apertura de sanitarios hombre o mujeres
String out_2="";            //Numero de rele que se relaciona con el QR esto es para apertura de sanitarios hombre o mujeres
int R1_HIGH=0;              //Defino si el Rele en opera en estado normal HIGH, o normal es LOW HIGH=1 el sele siempre activo y cambia a LOW (Cerradura Magenetica)
int R2_HIGH=0;              //Defino si el Rele en opera en estado normal HIGH, o normal es LOW HIGH=1 el sele siempre activo y cambia a LOW (Cerradura Magenetica)
String TipoCaja="Playa";    //origen del pago
// int nId = 0;                //Id de transaccion
// int nTiempo = 0;            //tiempo en segundos
double dPreUni = 0.0;       //Precio Unitario 
// double dCantidad =0;        //Candidad de unidades a facturar
String sProducto = "";      //Detalle de producto
String sIdProd = "";        //Detalle de producto
String Detalle = "";        //Detalle de producto
// String sStatus ="";         //Estado del pago
// double dImporte = 0;        //importe total de la venta
// String sId ="";             //Obtengo el id del pago
// int MyTiempo = 0;           //Tiempo restante y valor fundamental para la activacion o no del IOT
String sTiempo="00:00";     //Formato de Hora y munutos para el display
// String ElTiempo="00:00";    //Formato de Hora y munutos para el display
// String Linea1 ="";          //Variable que define la primerla linea del display lo cargo en variable para analizar y no actualizar, de esa menera evito el parpadeo del display
// String Linea2 ="";          //Variable que define la primerla linea del display lo cargo en variable para analizar y no actualizar, de esa menera evito el parpadeo del display
// String Linea3 ="";          //Variable que define la primerla linea del display lo cargo en variable para analizar y no actualizar, de esa menera evito el parpadeo del display
// String Linea4 ="";          //Variable que define la primerla linea del display lo cargo en variable para analizar y no actualizar, de esa menera evito el parpadeo del display
// int nEstado =0;             //Estado de operracion.
// int EstIni =0;              //Timer contadir de inicilizacion
String sDispositivo="";     //Nombre del dispositivo
int nTipoQR=0;              //Tipo de aplicacion de pago 0=MP 1=AppYPF
String sVersion="STL4.3x8";   //Version - fix static IP off-by-one
String sFechaVer = __DATE__ ; //Fecha de compilacion
// bool bCancelo =false;       //Variable que establece si se tiene que insertar en la tabla cancelaciones
bool hasInternetAvailable = false; // true cuando hay salida a Internet (HTTP)
String sMac ="";             //numero de serie de la MacAdress
String MyIP="";                //cuando el Dipositivo de conecta a la red
String SignalWifi="Muy débil"; //nivel de señal de wifi
String myPass ="";             //Pasword del equipo
String IP_Master ="";          //IP de Master para expansion
// int nOrdenCompleta=0;       //Variable que utilizo para saber que se inserto el detalle_tienda el resgirstro
int Autonomo=0;             //Variable que indica si el dipositivo tiene monedero o no para funcionar sin WiFi
bool bInicializo=false;     //Varible que idica si se inicializaron todas las varibales
// int ncont=0;                // Contador que utilico para mostar mensaje de JPV
String sfecha = ""; //Fecha actual para insertar el regritro en la base de datos
String shora = ""; //Hora actual para insertar el regitro en la base datos
// int D20x4 =0; //Variable que defince si el VM funciona con display de 16x2 o 20x4
int debug =0; //Varible que define si se habilita el logueo por puerto serie
int nReset=0; //Contador de reset o reset fabrica
// int reintentos=0; //varible que inicializo, por si hay algun microcorte en el pulsador para el dispenser de agua caliente

// String NombreJPV =""; //Variable con el nombre del operario de JPV
// String IdJPV=""; //Variable donde se carga la tarjeta JPV
// int JPV_True=0; // Variable que difine si la tarjeta JPV leida evalida o no
String sMasterKey=""; //Se incialica al inicar el dispositivo con el calor de la tarjeta Master para dar de alta sin necesidad del sistema
// bool bMasterKey =false; //Variable que se incializa al pasar la tarjeta masterKey paasa saber si la proxima tarjeta se inserta o no

// bool bCospel=false;    //variable que utilizo para saber si el pago se realiza por QR o Fichas
// bool nfcInitialized = false;  // Bandera para indicar si el NFC está inicializado
int contadorcito=0;     // contador enviar un registro al VPS y loguera saña de Wifi y estabilidad al IOT.Test
// int conta_dis=0;        // contador que utilizo para mostrar mensaje en el display
// int conta =0;           // Contador de espera para el display
int nContRST=0;           // Contador que utilizo para reiniciar el dipositivo cuando no tengo internet
//conecta esp32-310048 al wifi
// bool Pulsador=false;    // Estado del pulsador del dispenser de agua caliente



//String currentVersion = "1.0.0";

int Slave =0; //En el caso que se este utilizando como replicador de apertura para baños para JPV

// int sponsorid=413464665;
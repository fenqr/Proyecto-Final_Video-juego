#include "nivel1.h"
#include "pilar.h"
#include "robin.h"

#include <QBrush>
#include <QColor>
#include <QGraphicsPixmapItem>
#include <QGraphicsRectItem>
#include <QGraphicsScene>
#include <QLineF>
#include <QPen>
#include <QtMath>
#include <algorithm>
#include <stdexcept>

namespace
{
// Mapa diseñado en Tiled y registrado en recursos.qrc.
const QString RUTA_MAPA = ":/nivel1_verificado.tmj";

// Puntos de aparición (capa "Puntos de aparicion").
const QString APARICION_ROBIN = "spawn_robin";
const QString APARICION_GUARDIAN = "spawn_guardian";

// Distancias (px, desde los pies de Robin hasta la base visible del objeto)
constexpr double RADIO_INTERACCION = 60.0;   // E: leer, activar, recoger
constexpr double RADIO_AVISO_PILAR_LEJANO = 230.0;
constexpr double ALCANCE_HANA_HANA = 230.0;  // K sobre el pilar lejano
constexpr double RADIO_PUERTA = 80.0;

// Combate
constexpr double ALCANCE_ATAQUE = 55.0;        // J
constexpr int DANIO_ATAQUE = 10;
constexpr double ALCANCE_ATAQUE_HANA = 150.0;  // K sobre el guardián
constexpr int DANIO_ATAQUE_HANA = 25;
constexpr double RADIO_IMPACTO_HANA = 40.0;    // el guardián debe seguir aquí al brotar las manos
constexpr int PENALIZACION_VIDA = 20;          // al fallar la secuencia
constexpr double PENALIZACION_ENERGIA = 25.0;
constexpr double BLOQUEO_PILARES = 3.0;        // s sin poder activar pilares tras un error

// Hana Hana no Mi
constexpr double COSTE_HANA_HANA = 35.0;
constexpr double SEGUNDOS_FOTOGRAMA_HANA = 0.10;
constexpr int TAMANIO_EFECTO_HANA = 72;        // px
constexpr int ALTO_EFECTO_ATAQUE_HANA = 80;    // px
constexpr int FOTOGRAMA_IMPACTO_HANA = 3;      // las manos sujetan al guardián

// Puerta
constexpr double SEGUNDOS_FOTOGRAMA_PUERTA = 0.30;

// Final del nivel: fundido a negro tras el último diálogo.
constexpr double DURACION_FUNDIDO = 1.5;       // s

// Umbral de la puerta: franja dentro del hueco, por encima del borde inferior
// de la colisión de la puerta. Al pisarla (pies de Robin) termina el nivel.
constexpr double PROFUNDIDAD_UMBRAL = 20.0;    // px desde el borde inferior hacia dentro
constexpr double ALTO_ZONA_UMBRAL = 16.0;      // px
constexpr double MARGEN_LATERAL_UMBRAL = 2.0;  // px
constexpr double RADIO_AVISO_GUARDIAN = 45.0;  // px bajo el umbral
constexpr double PAUSA_AVISO_GUARDIAN = 3.0;   // s entre avisos

// Persecución: si el guardián avanza menos de esta fracción de lo esperado,
// está bloqueado y busca un desvío durante DURACION_DESVIO segundos.
constexpr double FRACCION_BLOQUEO = 0.3;
constexpr double DURACION_DESVIO = 0.6;

// Profundidades corregidas por id de Tiled (raíces de los árboles detrás de la
// terraza de montaña; ver explicación en corregirProfundidades()).
struct AjusteProfundidad
{
    int idTiled;
    double profundidad;
};
const AjusteProfundidad AJUSTES_PROFUNDIDAD[] = {
    {13, 248.0},   // árbol izquierdo superior
    {14, 248.0},   // árbol izquierdo inferior
    {2, 250.0},    // terraza circular de montaña
    {6, 251.0}     // escalera lateral de esa terraza
};

// Retratos de Robin (recursos/interfaz/retratos)
const QString RETRATO_NEUTRAL = ":/recursos/interfaz/retratos/f01_c01.png";
const QString RETRATO_LUPA = ":/recursos/interfaz/retratos/f01_c02.png";
const QString RETRATO_SORPRESA = ":/recursos/interfaz/retratos/f01_c03.png";
const QString RETRATO_ALEGRE = ":/recursos/interfaz/retratos/f01_c04.png";
const QString RETRATO_PENSATIVA = ":/recursos/interfaz/retratos/f01_c05.png";
const QString RETRATO_PREOCUPADA = ":/recursos/interfaz/retratos/f01_c06.png";

const QString NOMBRE_ROBIN = "Robin";

QString nombreDificultad(Dificultad dificultad)
{
    switch (dificultad)
    {
    case Dificultad::Facil:   return "Fácil";
    case Dificultad::Normal:  return "Normal";
    case Dificultad::Dificil: return "Difícil";
    }
    return "Normal";
}

// Pilares: nombre en Tiled, símbolo, imagen encendida y si exige Hana Hana.
struct DefinicionPilar
{
    const char *nombreObjeto;
    Simbolo simbolo;
    const char *imagenEncendido;
    bool requiereHanaHana;
};

const DefinicionPilar DEFINICION_PILARES[] = {
    {"pilar_montana", Simbolo::Montana, ":/recursos/nivel1/objetos/pilares/f02_c04.png", false},
    {"pilar_agua",    Simbolo::Agua,    ":/recursos/nivel1/objetos/pilares/f02_c03.png", true},
    {"pilar_sol",     Simbolo::Sol,     ":/recursos/nivel1/objetos/pilares/f02_c02.png", false}
};

std::runtime_error faltaObjeto(const QString &nombre)
{
    return std::runtime_error(("El mapa no tiene el objeto interactivo: " + nombre).toStdString());
}

QPixmap cargarImagen(const QString &ruta)
{
    QPixmap imagen(ruta);
    if (imagen.isNull())
        throw std::runtime_error(("No se pudo cargar el recurso: " + ruta).toStdString());
    return imagen;
}
}

Nivel1::Nivel1(QGraphicsScene *escena, Dificultad dificultad)
    : Nivel(escena),
      dificultad(dificultad),
      robin(nullptr),
      guardian(nullptr),
      puzzle({Simbolo::Montana, Simbolo::Agua, Simbolo::Sol}),
      pilares{nullptr, nullptr, nullptr},
      bloqueoPilares(0.0),
      puerta(nullptr),
      fotogramaPuerta(0),
      tiempoPuerta(0.0),
      puertaAnimando(false),
      puertaAbierta(false),
      efectoHana(nullptr),
      fotogramaHana(0),
      tiempoHana(0.0),
      hanaActiva(false),
      pilarObjetivoHana(nullptr),
      efectoAtaqueHana(nullptr),
      fotogramaAtaqueHana(0),
      tiempoAtaqueHana(0.0),
      ataqueHanaActivo(false),
      danioHanaAplicado(false),
      fondoBarraGuardian(nullptr),
      barraGuardian(nullptr),
      umbralLiberado(false),
      tiempoAvisoUmbral(0.0),
      fundido(nullptr),
      tiempoFundido(0.0),
      guardianDerrotado(false),
      entradaAnunciada(false),
      finalPendiente(false),
      fundiendo(false),
      finalizado(false)
{
}

Nivel1::~Nivel1()
{
    // Pilares, guardián y Robin son objetos creados con new: se liberan aquí.
    // Sus sprites se retiran de la escena en el destructor de Personaje; los
    // sprites de los pilares pertenecen al mapa y los libera Nivel.
    for (Pilar *&pilar : pilares)
    {
        delete pilar;
        pilar = nullptr;
    }

    delete guardian;
    guardian = nullptr;

    delete robin;
    robin = nullptr;
}

void Nivel1::inicializar()
{
    escena->setBackgroundBrush(QColor(35, 55, 40));

    // Terreno, estructuras, decoración, objetos interactivos, colisiones y
    // puntos de aparición salen del mapa de Tiled.
    cargarMapaTiled(RUTA_MAPA);
    corregirProfundidades();

    crearTablillas();
    crearPilares();
    prepararPuerta();
    prepararEfectos();
    prepararFundido();

    // Si una imagen no carga, el constructor lanza una excepción y no queda
    // ningún objeto a medio crear.
    robin = new Robin();
    robin->establecerPosicion(obtenerPuntoAparicion(APARICION_ROBIN));
    robin->agregarAEscena(escena);
    restringirALimites(robin);

    crearGuardian();

    actualizarHUD(robin->obtenerVida(), robin->obtenerVidaMaxima(),
                  robin->obtenerEnergia(), robin->obtenerEnergiaMaxima());

    // Confirma en pantalla la dificultad que realmente usa el guardián.
    mostrarAviso("Dificultad: " + nombreDificultad(guardian->obtenerDificultad()));
}

void Nivel1::actualizar(double dt, const EstadoTeclado &teclas)
{
    if (robin == nullptr)
        return;

    // Durante un diálogo, el efecto sobre el pilar lejano o el final, Robin no se mueve.
    const bool bloqueado = dialogoAbierto() || hanaActiva || finalPendiente || fundiendo
                           || finalizado;

    const int ejeX = bloqueado ? 0 : int(teclas.derecha) - int(teclas.izquierda);
    const int ejeY = bloqueado ? 0 : int(teclas.abajo) - int(teclas.arriba);

    const QPointF posicionAnterior = robin->obtenerPosicion();

    robin->establecerIntencionMovimiento(ejeX, ejeY);
    robin->actualizar(dt);                          // movimiento, combate y animación

    // No atraviesa el mapa ni al guardián (vivo o derrotado).
    std::vector<QRectF> obstaculos;
    if (guardian != nullptr)
        obstaculos.push_back(guardian->obtenerCajaPies(guardian->obtenerPosicion()));
    resolverColisiones(robin, posicionAnterior, obstaculos);
    restringirALimites(robin);                      // no sale de la escena

    // Con un diálogo abierto el guardián también se detiene.
    if (!dialogoAbierto())
        actualizarGuardian(dt);

    // El bloqueo de los pilares solo corre con el diálogo cerrado, para que
    // los 3 segundos se noten después de leer la advertencia.
    if (!dialogoAbierto())
        bloqueoPilares = std::max(0.0, bloqueoPilares - dt);
    for (Pilar *pilar : pilares)
        pilar->actualizar(dt);

    actualizarEfectoHana(dt);
    actualizarAtaqueHana(dt);
    actualizarPuerta(dt);
    comprobarUmbral(dt);
    actualizarFinal(dt);
    actualizarAvisos(dt);
    comprobarDerrotaRobin();

    actualizarHUD(robin->obtenerVida(), robin->obtenerVidaMaxima(),
                  robin->obtenerEnergia(), robin->obtenerEnergiaMaxima());
    actualizarBarraGuardian();
    actualizarDepuracion(robin);
}

void Nivel1::procesarAccion(Accion accion)
{
    // Con un diálogo abierto, E solo sirve para continuar o cerrar.
    if (dialogoAbierto())
    {
        if (accion == Accion::Interactuar)
            avanzarDialogo();
        return;
    }

    // Mientras se reproduce una animación importante o termina el nivel no se
    // aceptan acciones.
    if (robin == nullptr || hanaActiva || ataqueHanaActivo || puertaAnimando
        || finalPendiente || fundiendo || finalizado || !robin->puedeActuar())
        return;

    switch (accion)
    {
    case Accion::Interactuar: interactuar(); break;
    case Accion::Atacar:      atacar();      break;
    case Accion::HanaHana:    usarHanaHana(); break;
    }
}

Robin *Nivel1::obtenerRobin() const
{
    return robin;
}

Guardian *Nivel1::obtenerGuardian() const
{
    return guardian;
}

bool Nivel1::nivelCompletado() const
{
    // El vestigio arqueológico se descubrirá al final del nivel 2.
    return puzzle.estaResuelto() && puertaAbierta && guardianDerrotado;
}

bool Nivel1::haFinalizado() const
{
    return finalizado;
}

int Nivel1::numeroNivel() const
{
    return 1;
}

HistorialGuardian Nivel1::obtenerHistorialGuardian() const
{
    return guardian != nullptr ? guardian->obtenerHistorial() : HistorialGuardian();
}

// ===========================================================================
// Preparación
// ===========================================================================

void Nivel1::corregirProfundidades()
{
    // Las raíces de los dos árboles de la izquierda invaden en perspectiva la
    // terraza de montaña. La terraza debe quedar delante de ellas y Robin debe
    // poder pasar detrás de los troncos y dentro del anillo:
    //   - dentro del anillo los pies de Robin nunca suben de y = 254;
    //   - detrás de los troncos nunca bajan de y = 246.
    // Por eso: árboles 248 < terraza 250 < escalera 251. Se aplica desde el
    // código para no depender de propiedades guardadas en el mapa.
    for (const AjusteProfundidad &ajuste : AJUSTES_PROFUNDIDAD)
        fijarProfundidadObjeto(ajuste.idTiled, ajuste.profundidad);
}

void Nivel1::crearTablillas()
{
    // Las inscripciones describen los símbolos sin mostrarlos.
    const Tablilla definiciones[] = {
        {"tablilla_montana",
         "«Sobre ellas levantamos nuestro hogar, entre la tierra y el cielo».", {}},
        {"tablilla_agua",
         "«Por los caminos de piedra fluye aquello que alimenta nuestra tierra».", {}},
        {"tablilla_sol",
         "«Su luz despierta las semillas y anuncia el comienzo de un nuevo día».", {}},
        {"tablilla_orden",
         "«Primero aquello que nos sostiene, después aquello que nos nutre y "
         "finalmente aquello que nos ilumina».", {}}
    };

    for (const Tablilla &definicion : definiciones)
    {
        const ObjetoMapa *objeto = obtenerObjetoInteractivo(definicion.nombreObjeto);
        if (objeto == nullptr)
            throw faltaObjeto(definicion.nombreObjeto);

        Tablilla tablilla = definicion;
        tablilla.punto = objeto->baseVisible;
        tablillas.push_back(tablilla);
    }
}

void Nivel1::crearPilares()
{
    for (std::size_t i = 0; i < pilares.size(); ++i)
    {
        const DefinicionPilar &definicion = DEFINICION_PILARES[i];
        const ObjetoMapa *objeto = obtenerObjetoInteractivo(definicion.nombreObjeto);
        if (objeto == nullptr)
            throw faltaObjeto(definicion.nombreObjeto);

        // La imagen encendida ocupa exactamente el mismo lugar y volteo que la apagada.
        // El pilar encendido está dibujado más arriba dentro de su PNG: se alinea
        // por la base de su contorno para que no "suba" al activarse.
        const QPixmap encendido = prepararImagenParaObjeto(definicion.imagenEncendido, *objeto, true);

        pilares[i] = new Pilar(definicion.simbolo, objeto->sprite,
                               objeto->sprite->pixmap(), encendido,
                               objeto->baseVisible, definicion.requiereHanaHana);
    }
}

void Nivel1::prepararPuerta()
{
    puerta = obtenerObjetoInteractivo("puerta_templo");
    if (puerta == nullptr)
        throw faltaObjeto("puerta_templo");

    // Cuatro fotogramas: de cerrada (c01) a abierta (c04).
    for (int columna = 1; columna <= 4; ++columna)
    {
        const QString ruta = QString(":/recursos/nivel1/objetos/puerta/f01_c%1.png")
                                 .arg(columna, 2, 10, QChar('0'));
        fotogramasPuerta.push_back(prepararImagenParaObjeto(ruta, *puerta));
    }
}

void Nivel1::prepararEfectos()
{
    // Brazo que surge entre pétalos (activar el pilar lejano). Todos los
    // fotogramas comparten lienzo y escala: no cambian de tamaño ni se mueven.
    std::vector<QString> rutas;
    for (int fila = 1; fila <= 2; ++fila)
        for (int columna = 1; columna <= 3; ++columna)
            rutas.push_back(QString(":/recursos/nivel1/efectos/hana_interaccion/f%1_c%2.png")
                                .arg(fila, 2, 10, QChar('0'))
                                .arg(columna, 2, 10, QChar('0')));
    animacionHana = normalizarFotogramas(rutas, TAMANIO_EFECTO_HANA, false, -1);

    efectoHana = new QGraphicsPixmapItem();
    efectoHana->setOffset(-animacionHana.anclaCentro);   // se coloca por su centro
    efectoHana->setZValue(Profundidad::PRIMER_PLANO - 1);
    efectoHana->setVisible(false);
    agregarElemento(efectoHana);

    // Manos que brotan del suelo y sujetan al guardián (ataque especial).
    rutas.clear();
    for (int columna = 1; columna <= 6; ++columna)
        rutas.push_back(QString(":/recursos/nivel1/efectos/hana_ataque/f01_c%1.png")
                            .arg(columna, 2, 10, QChar('0')));
    animacionAtaqueHana = normalizarFotogramas(rutas, ALTO_EFECTO_ATAQUE_HANA, false, -1);

    efectoAtaqueHana = new QGraphicsPixmapItem();
    efectoAtaqueHana->setOffset(-animacionAtaqueHana.anclaBase);   // la base toca el suelo
    efectoAtaqueHana->setZValue(Profundidad::PRIMER_PLANO - 1);
    efectoAtaqueHana->setVisible(false);
    agregarElemento(efectoAtaqueHana);
}

void Nivel1::prepararFundido()
{
    // Rectángulo negro sobre toda la escena (incluida la interfaz); empieza
    // transparente y se oscurece al terminar el nivel.
    fundido = new QGraphicsRectItem(limites);
    fundido->setBrush(QColor(0, 0, 0));
    fundido->setPen(Qt::NoPen);
    fundido->setZValue(Profundidad::INTERFAZ + 50);
    fundido->setOpacity(0.0);
    fundido->setVisible(false);
    agregarElemento(fundido);
}

void Nivel1::crearGuardian()
{
    guardian = new Guardian(Guardian::configuracionNivel1(dificultad), dificultad);
    guardian->establecerPuntoInicial(obtenerPuntoAparicion(APARICION_GUARDIAN));
    guardian->agregarAEscena(escena);

    // Barra de vida sobre su cabeza.
    fondoBarraGuardian = new QGraphicsRectItem(0, 0, 50, 6);
    fondoBarraGuardian->setBrush(QColor(20, 20, 20, 200));
    fondoBarraGuardian->setPen(Qt::NoPen);
    fondoBarraGuardian->setZValue(Profundidad::INTERFAZ - 2);
    agregarElemento(fondoBarraGuardian);

    barraGuardian = new QGraphicsRectItem(0, 0, 50, 6);
    barraGuardian->setBrush(QColor(220, 140, 40));
    barraGuardian->setPen(Qt::NoPen);
    barraGuardian->setZValue(Profundidad::INTERFAZ - 1);
    agregarElemento(barraGuardian);
}

// ===========================================================================
// Interacciones
// ===========================================================================

void Nivel1::interactuar()
{
    const QPointF pies = robin->obtenerPosicion();

    // 1. Tablillas cercanas: se leen.
    for (const Tablilla &tablilla : tablillas)
    {
        if (QLineF(pies, tablilla.punto).length() <= RADIO_INTERACCION)
        {
            hablarRobin(RETRATO_LUPA, {"La inscripción de la tablilla dice:\n"
                                       + tablilla.inscripcion});
            return;
        }
    }

    // 2. Pilares al alcance de la mano.
    for (Pilar *pilar : pilares)
    {
        if (!pilar->requiereHanaHana() && pilar->distanciaA(pies) <= RADIO_INTERACCION)
        {
            if (bloqueoPilares > 0.0)
            {
                mostrarAviso(QString("Los pilares no responden: %1 s")
                                 .arg(bloqueoPilares, 0, 'f', 1));
                return;
            }
            activarPilar(pilar);
            return;
        }
    }

    // 3. Pilar lejano: con E no se alcanza.
    for (Pilar *pilar : pilares)
    {
        if (pilar->requiereHanaHana() && pilar->distanciaA(pies) <= RADIO_AVISO_PILAR_LEJANO)
        {
            hablarRobin(RETRATO_PENSATIVA,
                        {"Ese pilar está fuera de mi alcance. Tal vez con la Hana Hana no Mi "
                         "pueda llegar hasta él (K)."});
            return;
        }
    }

    // 4. Entrada del templo: cerrada da una pista; abierta y con el guardián
    //    derrotado termina el nivel; si falta algo, Robin lo indica.
    if (QLineF(pies, puerta->baseVisible).length() <= RADIO_PUERTA)
    {
        if (!puertaAbierta)
        {
            hablarRobin(RETRATO_PENSATIVA,
                        {"La puerta está sellada. Los pilares de las terrazas deben tener "
                         "algo que ver con ella."});
        }
        else if (!nivelCompletado())
        {
            hablarRobin(RETRATO_PENSATIVA, describirPendientes());
        }
        // Con todo cumplido no hace falta E: basta con entrar caminando.
    }
}

void Nivel1::atacar()
{
    if (!robin->iniciarAtaque())
        return;   // aún en enfriamiento

    if (guardian == nullptr || guardian->estaDerrotado())
        return;

    // Alcanza si el guardián está cerca y delante de Robin.
    const QPointF diferencia = guardian->obtenerPosicion() - robin->obtenerPosicion();
    const double distancia = qSqrt(diferencia.x() * diferencia.x()
                                   + diferencia.y() * diferencia.y());
    const QPointF frente = robin->obtenerVectorOrientacion();
    const double alineacion = distancia > 1.0
        ? (diferencia.x() * frente.x() + diferencia.y() * frente.y()) / distancia
        : 1.0;

    if (distancia <= ALCANCE_ATAQUE && (alineacion > 0.3 || distancia < 30.0))
        guardian->recibirAtaque(TipoAtaque::Normal, DANIO_ATAQUE);
}

void Nivel1::usarHanaHana()
{
    const QPointF pies = robin->obtenerPosicion();

    // Objetivos válidos: el pilar lejano (si aún no está activado) y el guardián.
    Pilar *pilarObjetivo = nullptr;
    double distanciaPilar = 1e9;
    for (Pilar *pilar : pilares)
    {
        const double distancia = pilar->distanciaA(pies);
        if (pilar->requiereHanaHana() && !pilar->estaActivo() && !puzzle.estaResuelto()
            && distancia <= ALCANCE_HANA_HANA && distancia < distanciaPilar)
        {
            pilarObjetivo = pilar;
            distanciaPilar = distancia;
        }
    }

    double distanciaGuardian = 1e9;
    if (guardian != nullptr && !guardian->estaDerrotado())
        distanciaGuardian = QLineF(pies, guardian->obtenerPosicion()).length();
    const bool guardianObjetivo = distanciaGuardian <= ALCANCE_ATAQUE_HANA
                                  && distanciaGuardian < distanciaPilar;

    // Pilar bloqueado tras un error: aviso y no se gasta energía.
    if (!guardianObjetivo && pilarObjetivo != nullptr && bloqueoPilares > 0.0)
    {
        mostrarAviso(QString("Los pilares no responden: %1 s").arg(bloqueoPilares, 0, 'f', 1));
        return;
    }

    // Sin objetivo, en enfriamiento o sin energía: aviso breve y no se gasta nada.
    if (pilarObjetivo == nullptr && !guardianObjetivo)
    {
        mostrarAviso("Hana Hana: no hay ningún objetivo al alcance");
        return;
    }
    if (robin->especialEnEnfriamiento())
    {
        mostrarAviso(QString("Hana Hana en enfriamiento: %1 s")
                         .arg(robin->obtenerEnfriamientoEspecial(), 0, 'f', 1));
        return;
    }
    if (!robin->consumirEnergia(COSTE_HANA_HANA))
    {
        mostrarAviso(QString("Energía insuficiente: %1 / %2")
                         .arg(int(robin->obtenerEnergia()))
                         .arg(int(COSTE_HANA_HANA)));
        return;
    }

    robin->iniciarEspecial();

    if (guardianObjetivo)
    {
        // Las manos brotan donde estaba el guardián; el daño se decide en el
        // fotograma de impacto según si sigue allí.
        puntoImpactoHana = guardian->obtenerPosicion();
        efectoAtaqueHana->setPixmap(animacionAtaqueHana.fotogramas.front());
        efectoAtaqueHana->setPos(puntoImpactoHana);
        efectoAtaqueHana->setVisible(true);
        fotogramaAtaqueHana = 0;
        tiempoAtaqueHana = 0.0;
        danioHanaAplicado = false;
        ataqueHanaActivo = true;
        return;
    }

    // Pilar lejano: un brazo aparece sobre su cuerpo y lo activa al terminar.
    const QPointF base = pilarObjetivo->obtenerPuntoInteraccion();
    efectoHana->setPixmap(animacionHana.fotogramas.front());
    efectoHana->setPos(base.x(), base.y() - 60.0);
    efectoHana->setVisible(true);

    pilarObjetivoHana = pilarObjetivo;
    fotogramaHana = 0;
    tiempoHana = 0.0;
    hanaActiva = true;
}

void Nivel1::activarPilar(Pilar *pilar)
{
    switch (puzzle.registrar(pilar->obtenerSimbolo()))
    {
    case ResultadoPuzzle::Correcto:
        pilar->activar();
        hablarRobin(RETRATO_PENSATIVA, {"El símbolo del pilar se ilumina."});
        break;

    case ResultadoPuzzle::Completado:
        pilar->activar();
        iniciarAperturaPuerta();
        hablarRobin(RETRATO_ALEGRE,
                    {"¡Los tres pilares brillan a la vez!",
                     "Se escucha piedra moviéndose... La puerta del templo se está abriendo."});
        break;

    case ResultadoPuzzle::Incorrecto:
        // Se aplica una sola vez por error (cada pulsación es una acción y
        // después los pilares quedan bloqueados). El puzzle ya se reinició.
        for (Pilar *cada : pilares)
        {
            cada->desactivar();
            cada->iniciarDestello();
        }
        bloqueoPilares = BLOQUEO_PILARES;
        robin->reducirEnergia(PENALIZACION_ENERGIA);
        // Si la vida llega a 0 se usa el sistema de derrota y reinicio existente.
        robin->recibirGolpe(PENALIZACION_VIDA, true);
        hablarRobin(RETRATO_PREOCUPADA,
                    {"No debería activar estos mecanismos sin comprender las inscripciones. "
                     "Un error más podría costarme caro."});
        break;

    case ResultadoPuzzle::Repetido:
        hablarRobin(RETRATO_NEUTRAL, {"Este pilar ya está encendido."});
        break;

    case ResultadoPuzzle::YaResuelto:
        hablarRobin(RETRATO_NEUTRAL, {"Los pilares ya cumplieron su propósito."});
        break;
    }
}

void Nivel1::hablarRobin(const QString &rutaRetrato, const std::vector<QString> &paginas)
{
    mostrarDialogo(NOMBRE_ROBIN, rutaRetrato, paginas);
}

std::vector<QString> Nivel1::describirPendientes() const
{
    QString texto = "Aún me falta:";
    if (!puzzle.estaResuelto())
        texto += "\n• Resolver el acertijo de los pilares.";
    if (!guardianDerrotado)
        texto += "\n• Neutralizar al guardián.";
    return {texto};
}

void Nivel1::comprobarFinNivel()
{
    // Cuando ya no falta nada, se indica dónde terminar el nivel.
    if (!entradaAnunciada && nivelCompletado())
    {
        entradaAnunciada = true;
        mostrarAviso("La entrada del templo está despejada");
    }
}

// ===========================================================================
// Combate
// ===========================================================================

void Nivel1::actualizarGuardian(double dt)
{
    if (guardian == nullptr)
        return;

    const QPointF anterior = guardian->obtenerPosicion();

    // Ciclo del agente: percibir -> razonar -> actuar (dentro de actualizar).
    guardian->percibir(robin->obtenerPosicion(), robin->estaVivo() && !robin->esInvulnerable());
    guardian->razonar();
    guardian->actualizar(dt);

    // El guardián tampoco atraviesa a Robin.
    const std::vector<QRectF> obstaculos = {robin->obtenerCajaPies(robin->obtenerPosicion())};
    resolverColisiones(guardian, anterior, obstaculos);
    restringirALimites(guardian);

    // Si un obstáculo lo frenó mientras perseguía o regresaba, busca un rodeo.
    const EstadoGuardian estado = guardian->obtenerEstado();
    if ((estado == EstadoGuardian::Perseguir || estado == EstadoGuardian::Regresar)
        && !guardian->estaDesviandose())
    {
        const QPointF velocidad = guardian->obtenerVelocidad();
        const double esperado = qSqrt(velocidad.x() * velocidad.x()
                                      + velocidad.y() * velocidad.y()) * dt;
        const double recorrido = QLineF(anterior, guardian->obtenerPosicion()).length();
        if (esperado > 0.5 && recorrido < FRACCION_BLOQUEO * esperado)
            buscarDesvioGuardian();
    }

    // El golpe solo daña si Robin sigue a su alcance en el momento del impacto.
    if (guardian->golpeEnEsteMomento() && robin->estaVivo()
        && QLineF(guardian->obtenerPosicion(), robin->obtenerPosicion()).length()
               <= guardian->obtenerRangoAtaque() + 12.0)
    {
        if (!robin->esInvulnerable())
        {
            robin->recibirGolpe(guardian->obtenerDanio());
            guardian->registrarGolpeAcertado();
        }
    }

    if (guardian->estaDerrotado() && !guardianDerrotado)
    {
        guardianDerrotado = true;
        hablarRobin(RETRATO_SORPRESA,
                    {"El guardián se derrumbó... pero sus piedras todavía vibran.",
                     "Tengo la sensación de que recordará cómo luché."});
        comprobarFinNivel();
    }
}

void Nivel1::buscarDesvioGuardian()
{
    // Prueba direcciones giradas respecto a la que quería seguir y elige la
    // primera que no choca con el mapa ni con Robin. Así rodea obstáculos
    // sencillos (troncos, rocas, bordes) sin quedarse atascado.
    const QPointF velocidad = guardian->obtenerVelocidad();
    const double angulo = qAtan2(velocidad.y(), velocidad.x());
    const QPointF posicion = guardian->obtenerPosicion();
    const QRectF cajaRobin = robin->obtenerCajaPies(robin->obtenerPosicion());

    const double giros[] = {45.0, -45.0, 90.0, -90.0, 135.0, -135.0};
    for (double giro : giros)
    {
        const double radianes = angulo + qDegreesToRadians(giro);
        const QPointF direccion(qCos(radianes), qSin(radianes));
        const QRectF prueba = guardian->obtenerCajaPies(posicion + direccion * 14.0);
        if (!hayColision(prueba) && !prueba.intersects(cajaRobin))
        {
            guardian->establecerDesvio(direccion, DURACION_DESVIO);
            return;
        }
    }
}

void Nivel1::actualizarBarraGuardian()
{
    if (guardian == nullptr || barraGuardian == nullptr)
        return;

    const bool visible = !guardian->estaDerrotado();
    fondoBarraGuardian->setVisible(visible);
    barraGuardian->setVisible(visible);
    if (!visible)
        return;

    const QPointF pies = guardian->obtenerPosicion();
    const double alto = guardian->obtenerTamanio().height();
    const QPointF origen(pies.x() - 25.0, pies.y() - alto - 10.0);
    const double fraccion = double(guardian->obtenerVida()) / guardian->obtenerVidaMaxima();

    fondoBarraGuardian->setPos(origen);
    barraGuardian->setPos(origen);
    barraGuardian->setRect(0, 0, 50.0 * qBound(0.0, fraccion, 1.0), 6);
}

void Nivel1::comprobarDerrotaRobin()
{
    if (!robin->animacionDerrotaTerminada())
        return;

    // Robin reaparece en la entrada; el guardián vuelve a su puesto con vida
    // completa pero conserva lo aprendido. El progreso del acertijo se mantiene.
    robin->reaparecer(obtenerPuntoAparicion(APARICION_ROBIN));
    if (guardian != nullptr && !guardian->estaDerrotado())
        guardian->restablecer();

    hablarRobin(RETRATO_PREOCUPADA,
                {"Uf... tuve que retirarme para recuperar fuerzas.",
                 "Esta vez observaré mejor los movimientos del guardián."});
}

// ===========================================================================
// Animaciones
// ===========================================================================

void Nivel1::iniciarAperturaPuerta()
{
    puertaAnimando = true;
    fotogramaPuerta = 0;
    tiempoPuerta = 0.0;
}

void Nivel1::actualizarPuerta(double dt)
{
    if (!puertaAnimando)
        return;

    tiempoPuerta += dt;
    if (tiempoPuerta < SEGUNDOS_FOTOGRAMA_PUERTA)
        return;

    tiempoPuerta -= SEGUNDOS_FOTOGRAMA_PUERTA;
    ++fotogramaPuerta;

    if (fotogramaPuerta < int(fotogramasPuerta.size()))
    {
        puerta->sprite->setPixmap(fotogramasPuerta[fotogramaPuerta]);
        return;
    }

    // Último fotograma mostrado: la puerta queda abierta. Su colisión se
    // conserva mientras el guardián siga en pie (ver comprobarUmbral()).
    puertaAnimando = false;
    puertaAbierta = true;
    comprobarFinNivel();
}

void Nivel1::actualizarEfectoHana(double dt)
{
    if (!hanaActiva)
        return;

    tiempoHana += dt;
    while (tiempoHana >= SEGUNDOS_FOTOGRAMA_HANA)
    {
        tiempoHana -= SEGUNDOS_FOTOGRAMA_HANA;
        ++fotogramaHana;

        if (fotogramaHana >= int(animacionHana.fotogramas.size()))
        {
            // Fin del efecto: el brazo alcanzó el pilar.
            efectoHana->setVisible(false);
            hanaActiva = false;
            Pilar *objetivo = pilarObjetivoHana;
            pilarObjetivoHana = nullptr;
            activarPilar(objetivo);
            return;
        }
        efectoHana->setPixmap(animacionHana.fotogramas[fotogramaHana]);
    }
}

void Nivel1::actualizarAtaqueHana(double dt)
{
    if (!ataqueHanaActivo)
        return;

    tiempoAtaqueHana += dt;
    while (tiempoAtaqueHana >= SEGUNDOS_FOTOGRAMA_HANA)
    {
        tiempoAtaqueHana -= SEGUNDOS_FOTOGRAMA_HANA;
        ++fotogramaAtaqueHana;

        if (fotogramaAtaqueHana >= int(animacionAtaqueHana.fotogramas.size()))
        {
            efectoAtaqueHana->setVisible(false);
            ataqueHanaActivo = false;
            return;
        }
        efectoAtaqueHana->setPixmap(animacionAtaqueHana.fotogramas[fotogramaAtaqueHana]);

        // Las manos se cierran: solo dañan si el guardián sigue en la zona.
        if (fotogramaAtaqueHana == FOTOGRAMA_IMPACTO_HANA && !danioHanaAplicado)
        {
            danioHanaAplicado = true;
            if (guardian != nullptr && !guardian->estaDerrotado())
            {
                const double distancia = QLineF(guardian->obtenerPosicion(), puntoImpactoHana).length();
                if (distancia <= RADIO_IMPACTO_HANA)
                {
                    // Dentro de la zona el agente aún puede intentar esquivar.
                    if (!guardian->recibirAtaque(TipoAtaque::Especial, DANIO_ATAQUE_HANA))
                        mostrarAviso("¡El guardián esquivó las manos!");
                }
                else
                {
                    mostrarAviso("¡El guardián se apartó a tiempo!");
                }
            }
        }
    }
}

void Nivel1::comprobarUmbral(double dt)
{
    if (!puertaAbierta || finalPendiente || fundiendo || finalizado)
        return;

    const QPointF pies = robin->obtenerPosicion();
    tiempoAvisoUmbral = std::max(0.0, tiempoAvisoUmbral - dt);

    // 1. Puerta abierta pero guardián en pie: la colisión sigue cerrando el
    //    paso. Si Robin se acerca, se le recuerda por qué.
    if (!guardianDerrotado)
    {
        if (tiempoAvisoUmbral <= 0.0
            && QLineF(pies, puerta->baseVisible).length() <= RADIO_AVISO_GUARDIAN)
        {
            mostrarAviso("El guardián aún protege el templo");
            tiempoAvisoUmbral = PAUSA_AVISO_GUARDIAN;
        }
        return;
    }

    // 2. Puerta abierta y guardián derrotado: se libera el paso una sola vez.
    //    Solo se quita la colisión que cabe dentro de la puerta; las paredes y
    //    escaleras del templo se conservan. La puerta pasa detrás de Robin para
    //    que se la vea entrar en el hueco.
    if (!umbralLiberado)
    {
        umbralLiberado = true;
        QRectF hueco = eliminarColisionesDentroDe(puerta->rectangulo.adjusted(-2.0, -2.0, 2.0, 2.0));
        if (hueco.isEmpty())   // mapa sin colisión de puerta: se usa la base visible
            hueco = QRectF(puerta->rectangulo.left(), puerta->rectangulo.top(),
                           puerta->rectangulo.width(), puerta->baseVisible.y() - puerta->rectangulo.top());

        // Franja que cubre todo el ancho del hueco: Robin no puede rodearla.
        zonaUmbral = QRectF(hueco.left() + MARGEN_LATERAL_UMBRAL,
                            hueco.bottom() - PROFUNDIDAD_UMBRAL,
                            hueco.width() - 2.0 * MARGEN_LATERAL_UMBRAL,
                            ALTO_ZONA_UMBRAL);
        // Justo por encima de la franja: Robin (z = y de sus pies) se dibuja
        // delante del hueco oscuro al pisar el umbral, sin quedar delante de
        // nada más (la vegetación superior sigue cubriéndolo).
        puerta->sprite->setZValue(zonaUmbral.top() - 1.0);
    }

    // 3. Los pies de Robin entran en la franja: comienza el final. Se detiene
    //    allí mismo (no avanza más ni se teletransporta).
    if (zonaUmbral.contains(pies))
    {
        robin->detener();
        hablarRobin(RETRATO_PENSATIVA,
                    {"Estas inscripciones… Hay algo más bajo estas ruinas. Debo continuar."});
        finalPendiente = true;   // al cerrar el diálogo empieza el fundido
    }
}

void Nivel1::actualizarFinal(double dt)
{
    // 1. Al cerrarse el último diálogo empieza el fundido.
    if (finalPendiente && !dialogoAbierto())
    {
        finalPendiente = false;
        fundiendo = true;
        tiempoFundido = 0.0;
        fundido->setVisible(true);
    }

    // 2. La pantalla se oscurece; al terminar, el nivel queda finalizado y
    //    Juego emite la señal nivelFinalizado(1).
    if (fundiendo)
    {
        tiempoFundido += dt;
        fundido->setOpacity(qBound(0.0, tiempoFundido / DURACION_FUNDIDO, 1.0));
        if (tiempoFundido >= DURACION_FUNDIDO)
        {
            fundiendo = false;
            finalizado = true;
        }
    }
}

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
#include <stdexcept>

namespace
{
// Mapa diseñado en Tiled y registrado en recursos.qrc.
const QString RUTA_MAPA = ":/nivel1_verificado.tmj";

// Puntos de aparición (capa "Puntos de aparicion").
const QString APARICION_ROBIN = "spawn_robin";
const QString APARICION_GUARDIAN = "spawn_guardian";
const QString APARICION_VESTIGIO = "spawn_vestigio";

// Distancias (px, desde los pies de Robin hasta la base visible del objeto)
constexpr double RADIO_INTERACCION = 60.0;   // E: leer, activar, recoger
constexpr double RADIO_AVISO_PILAR_LEJANO = 230.0;
constexpr double ALCANCE_HANA_HANA = 230.0;  // K sobre el pilar lejano
constexpr double RADIO_PUERTA = 80.0;

// Combate
constexpr double ALCANCE_ATAQUE = 72.0;        // J
constexpr int DANIO_ATAQUE = 10;
constexpr double ALCANCE_ATAQUE_HANA = 220.0;  // K sobre el guardián
constexpr int DANIO_ATAQUE_HANA = 25;
constexpr int PENALIZACION_ERROR = 5;          // vida perdida al fallar la secuencia

// Hana Hana no Mi
constexpr double COSTE_HANA_HANA = 25.0;
constexpr double SEGUNDOS_FOTOGRAMA_HANA = 0.10;
constexpr int TAMANIO_EFECTO_HANA = 72;        // px
constexpr int ALTO_EFECTO_ATAQUE_HANA = 80;    // px
constexpr int FOTOGRAMA_IMPACTO_HANA = 3;      // las manos sujetan al guardián

// Puerta y vestigio
constexpr double SEGUNDOS_FOTOGRAMA_PUERTA = 0.30;
constexpr int TAMANIO_VESTIGIO = 40;           // px
constexpr double SEGUNDOS_FOTOGRAMA_VESTIGIO = 0.25;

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
      vestigio(nullptr),
      fotogramaVestigio(0),
      tiempoVestigio(0.0),
      guardianDerrotado(false),
      vestigioRecogido(false),
      nivelAnunciado(false)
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
    prepararVestigio();

    // Si una imagen no carga, el constructor lanza una excepción y no queda
    // ningún objeto a medio crear.
    robin = new Robin();
    robin->establecerPosicion(obtenerPuntoAparicion(APARICION_ROBIN));
    robin->agregarAEscena(escena);
    restringirALimites(robin);

    crearGuardian();

    actualizarHUD(robin->obtenerVida(), robin->obtenerVidaMaxima(),
                  robin->obtenerEnergia(), robin->obtenerEnergiaMaxima());
}

void Nivel1::actualizar(double dt, const EstadoTeclado &teclas)
{
    if (robin == nullptr)
        return;

    // Durante un diálogo o el efecto sobre el pilar lejano, Robin no se mueve.
    const bool bloqueado = dialogoAbierto() || hanaActiva;

    const int ejeX = bloqueado ? 0 : int(teclas.derecha) - int(teclas.izquierda);
    const int ejeY = bloqueado ? 0 : int(teclas.abajo) - int(teclas.arriba);

    const QPointF posicionAnterior = robin->obtenerPosicion();

    robin->establecerIntencionMovimiento(ejeX, ejeY);
    robin->actualizar(dt);                          // movimiento, combate y animación
    resolverColisiones(robin, posicionAnterior);    // no atraviesa obstáculos
    restringirALimites(robin);                      // no sale de la escena

    // Con un diálogo abierto el guardián también se detiene.
    if (!dialogoAbierto())
        actualizarGuardian(dt);

    actualizarEfectoHana(dt);
    actualizarAtaqueHana(dt);
    actualizarPuerta(dt);
    actualizarVestigio(dt);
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

    // Mientras se reproduce una animación importante no se aceptan acciones.
    if (robin == nullptr || hanaActiva || ataqueHanaActivo || puertaAnimando
        || !robin->puedeActuar())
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
    return puzzle.estaResuelto() && puertaAbierta && guardianDerrotado && vestigioRecogido;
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
        const QPixmap encendido = prepararImagenParaObjeto(definicion.imagenEncendido, *objeto);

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
    // Brazo que surge entre pétalos (activar el pilar lejano).
    for (int fila = 1; fila <= 2; ++fila)
    {
        for (int columna = 1; columna <= 3; ++columna)
        {
            const QString ruta = QString(":/recursos/nivel1/efectos/hana_interaccion/f%1_c%2.png")
                                     .arg(fila, 2, 10, QChar('0'))
                                     .arg(columna, 2, 10, QChar('0'));
            fotogramasHana.push_back(cargarImagen(ruta).scaled(
                TAMANIO_EFECTO_HANA, TAMANIO_EFECTO_HANA, Qt::KeepAspectRatio,
                Qt::SmoothTransformation));
        }
    }

    efectoHana = new QGraphicsPixmapItem();
    efectoHana->setZValue(Profundidad::PRIMER_PLANO - 1);
    efectoHana->setVisible(false);
    agregarElemento(efectoHana);

    // Manos que brotan del suelo y sujetan al guardián (ataque especial).
    for (int columna = 1; columna <= 6; ++columna)
    {
        const QString ruta = QString(":/recursos/nivel1/efectos/hana_ataque/f01_c%1.png")
                                 .arg(columna, 2, 10, QChar('0'));
        fotogramasAtaqueHana.push_back(cargarImagen(ruta).scaledToHeight(
            ALTO_EFECTO_ATAQUE_HANA, Qt::SmoothTransformation));
    }

    efectoAtaqueHana = new QGraphicsPixmapItem();
    efectoAtaqueHana->setZValue(Profundidad::PRIMER_PLANO - 1);
    efectoAtaqueHana->setVisible(false);
    agregarElemento(efectoAtaqueHana);
}

void Nivel1::prepararVestigio()
{
    // Disco de piedra; c03 es su versión brillante. Se anima en ciclo.
    for (int columna = 1; columna <= 4; ++columna)
    {
        const QString ruta = QString(":/recursos/nivel1/objetos/vestigio/f01_c%1.png")
                                 .arg(columna, 2, 10, QChar('0'));
        fotogramasVestigio.push_back(cargarImagen(ruta).scaled(
            TAMANIO_VESTIGIO, TAMANIO_VESTIGIO, Qt::KeepAspectRatio, Qt::SmoothTransformation));
    }

    puntoVestigio = obtenerPuntoAparicion(APARICION_VESTIGIO);

    vestigio = new QGraphicsPixmapItem(fotogramasVestigio.front());
    vestigio->setOffset(-TAMANIO_VESTIGIO / 2.0, -TAMANIO_VESTIGIO);
    vestigio->setPos(puntoVestigio);
    vestigio->setZValue(puntoVestigio.y());
    vestigio->setVisible(false);   // aparece cuando se abre la puerta
    agregarElemento(vestigio);
}

void Nivel1::crearGuardian()
{
    guardian = new Guardian(Guardian::configuracionNivel1(dificultad));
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

    // 1. Vestigio visible y cercano: se recoge.
    if (vestigio->isVisible() && QLineF(pies, puntoVestigio).length() <= RADIO_INTERACCION)
    {
        vestigio->setVisible(false);
        vestigioRecogido = true;
        hablarRobin(RETRATO_SORPRESA,
                    {"¡Un disco de piedra tallado con un laberinto de caminos!",
                     "Es un hallazgo de esta aventura, pero recuerda los caminos y "
                     "terrazas de piedra que comunicaban la Ciudad Perdida."});
        comprobarFinNivel();
        return;
    }

    // 2. Tablillas cercanas: se leen.
    for (const Tablilla &tablilla : tablillas)
    {
        if (QLineF(pies, tablilla.punto).length() <= RADIO_INTERACCION)
        {
            hablarRobin(RETRATO_LUPA, {"La inscripción de la tablilla dice:\n"
                                       + tablilla.inscripcion});
            return;
        }
    }

    // 3. Pilares al alcance de la mano.
    for (Pilar *pilar : pilares)
    {
        if (!pilar->requiereHanaHana() && pilar->distanciaA(pies) <= RADIO_INTERACCION)
        {
            activarPilar(pilar);
            return;
        }
    }

    // 4. Pilar lejano: con E no se alcanza.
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

    // 5. Puerta: cerrada da una pista; abierta indica lo que falta.
    if (QLineF(pies, puerta->baseVisible).length() <= RADIO_PUERTA)
    {
        if (!puertaAbierta)
            hablarRobin(RETRATO_PENSATIVA,
                        {"La puerta está sellada. Los pilares de las terrazas deben tener "
                         "algo que ver con ella."});
        else if (!nivelCompletado())
            hablarRobin(RETRATO_PENSATIVA, describirPendientes());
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

    // Objetivos posibles: el pilar lejano y el guardián. Se elige el más cercano.
    Pilar *pilarObjetivo = nullptr;
    double distanciaPilar = 1e9;
    for (Pilar *pilar : pilares)
    {
        const double distancia = pilar->distanciaA(pies);
        if (pilar->requiereHanaHana() && distancia <= ALCANCE_HANA_HANA && distancia < distanciaPilar)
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

    // Sin objetivo válido no se gasta energía.
    if (pilarObjetivo == nullptr && !guardianObjetivo)
    {
        hablarRobin(RETRATO_NEUTRAL,
                    {"No hay nada a mi alcance para la Hana Hana no Mi desde aquí."});
        return;
    }

    // Hay objetivo, pero falta energía: aviso.
    if (!robin->consumirEnergia(COSTE_HANA_HANA))
    {
        hablarRobin(RETRATO_PREOCUPADA,
                    {QString("Necesito recuperar energía (%1 de %2) para usar la Hana Hana no Mi.")
                         .arg(int(robin->obtenerEnergia()))
                         .arg(int(COSTE_HANA_HANA))});
        return;
    }

    robin->iniciarEspecial();

    if (guardianObjetivo)
    {
        // Las manos brotan bajo el guardián; el daño llega en el fotograma de impacto.
        const QPointF base = guardian->obtenerPosicion();
        const QPixmap &primero = fotogramasAtaqueHana.front();
        efectoAtaqueHana->setPixmap(primero);
        efectoAtaqueHana->setPos(base.x() - primero.width() / 2.0,
                                 base.y() - primero.height() + 8.0);
        efectoAtaqueHana->setVisible(true);
        fotogramaAtaqueHana = 0;
        tiempoAtaqueHana = 0.0;
        danioHanaAplicado = false;
        ataqueHanaActivo = true;
        return;
    }

    // Pilar lejano: un brazo aparece sobre él y lo activa al terminar.
    const QPointF base = pilarObjetivo->obtenerPuntoInteraccion();
    efectoHana->setPos(base.x() - TAMANIO_EFECTO_HANA / 2.0, base.y() - 70.0);
    efectoHana->setPixmap(fotogramasHana.front());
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
        // El puzzle ya se reinició: todos los pilares se apagan y Robin pierde vida.
        for (Pilar *cada : pilares)
            cada->desactivar();
        robin->recibirGolpe(PENALIZACION_ERROR, true);
        hablarRobin(RETRATO_PREOCUPADA,
                    {"¡Ay! La piedra me devolvió una descarga y la luz de los pilares se apagó...",
                     "Creo que no seguí el orden correcto. Las tablillas deberían ayudarme."});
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
    if (!vestigioRecogido)
        texto += "\n• Recuperar el vestigio del templo.";
    return {texto};
}

void Nivel1::comprobarFinNivel()
{
    if (nivelAnunciado)
        return;

    if (nivelCompletado())
    {
        // El cambio automático al nivel 2 se implementará en el próximo bloque.
        nivelAnunciado = true;
        hablarRobin(RETRATO_ALEGRE,
                    {"El guardián ya no protege el templo y el vestigio está a salvo.",
                     "¡Nivel 1 completado! El camino hacia la cumbre está abierto."});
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
    resolverColisiones(guardian, anterior);
    restringirALimites(guardian);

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

    // Último fotograma mostrado: la puerta queda abierta y deja de bloquear.
    // Solo se eliminan las colisiones que caben dentro del rectángulo de la
    // puerta; las paredes y escaleras del templo no se tocan.
    puertaAnimando = false;
    puertaAbierta = true;
    eliminarColisionesDentroDe(puerta->rectangulo.adjusted(-2.0, -2.0, 2.0, 2.0));

    // Detrás de la puerta aparece el vestigio.
    vestigio->setVisible(true);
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

        if (fotogramaHana >= int(fotogramasHana.size()))
        {
            // Fin del efecto: el brazo alcanzó el pilar.
            efectoHana->setVisible(false);
            hanaActiva = false;
            Pilar *objetivo = pilarObjetivoHana;
            pilarObjetivoHana = nullptr;
            activarPilar(objetivo);
            return;
        }
        efectoHana->setPixmap(fotogramasHana[fotogramaHana]);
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

        if (fotogramaAtaqueHana >= int(fotogramasAtaqueHana.size()))
        {
            efectoAtaqueHana->setVisible(false);
            ataqueHanaActivo = false;
            return;
        }
        efectoAtaqueHana->setPixmap(fotogramasAtaqueHana[fotogramaAtaqueHana]);

        // Las manos sujetan al guardián: el agente decide si logra esquivarlas.
        if (fotogramaAtaqueHana == FOTOGRAMA_IMPACTO_HANA && !danioHanaAplicado)
        {
            danioHanaAplicado = true;
            if (guardian != nullptr)
                guardian->recibirAtaque(TipoAtaque::Especial, DANIO_ATAQUE_HANA);
        }
    }
}

void Nivel1::actualizarVestigio(double dt)
{
    if (vestigio == nullptr || !vestigio->isVisible())
        return;

    tiempoVestigio += dt;
    if (tiempoVestigio >= SEGUNDOS_FOTOGRAMA_VESTIGIO)
    {
        tiempoVestigio -= SEGUNDOS_FOTOGRAMA_VESTIGIO;
        fotogramaVestigio = (fotogramaVestigio + 1) % int(fotogramasVestigio.size());
        vestigio->setPixmap(fotogramasVestigio[fotogramaVestigio]);
    }
}

#include "nivel1.h"
#include "gestoraudio.h"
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
const QString RUTA_MAPA = ":/nivel1_verificado.tmj";

const QString APARICION_ROBIN = "spawn_robin";
const QString APARICION_GUARDIAN = "spawn_guardian";

constexpr double RADIO_INTERACCION = 60.0;
constexpr double RADIO_AVISO_PILAR_LEJANO = 230.0;
constexpr double ALCANCE_HANA_HANA = 230.0;
constexpr double RADIO_PUERTA = 80.0;

constexpr double ALCANCE_ATAQUE = 55.0;
constexpr int DANIO_ATAQUE = 10;
constexpr double ALCANCE_ATAQUE_HANA = 150.0;
constexpr int DANIO_ATAQUE_HANA = 25;
constexpr double RADIO_IMPACTO_HANA = 40.0;
constexpr int PENALIZACION_VIDA = 20;
constexpr double PENALIZACION_ENERGIA = 25.0;
constexpr double BLOQUEO_PILARES = 3.0;

constexpr double COSTE_HANA_HANA = 35.0;
constexpr double SEGUNDOS_FOTOGRAMA_HANA = 0.10;
constexpr int TAMANIO_EFECTO_HANA = 72;
constexpr int ALTO_EFECTO_ATAQUE_HANA = 80;
constexpr int FOTOGRAMA_IMPACTO_HANA = 3;

constexpr double SEGUNDOS_FOTOGRAMA_PUERTA = 0.30;

constexpr double DURACION_FUNDIDO = 1.5;

constexpr double PROFUNDIDAD_UMBRAL = 20.0;
constexpr double ALTO_ZONA_UMBRAL = 16.0;
constexpr double MARGEN_LATERAL_UMBRAL = 2.0;
constexpr double RADIO_AVISO_GUARDIAN = 45.0;
constexpr double PAUSA_AVISO_GUARDIAN = 3.0;

constexpr double FRACCION_BLOQUEO = 0.3;
constexpr double DURACION_DESVIO = 0.6;

struct AjusteProfundidad
{
    int idTiled;
    double profundidad;
};
const AjusteProfundidad AJUSTES_PROFUNDIDAD[] = {
    {13, 248.0},
    {14, 248.0},
    {2, 250.0},
    {6, 251.0}
};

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

    cargarMapaTiled(RUTA_MAPA);
    corregirProfundidades();

    crearTablillas();
    crearPilares();
    prepararPuerta();
    prepararEfectos();
    prepararFundido();

    robin = new Robin();
    robin->establecerPosicion(obtenerPuntoAparicion(APARICION_ROBIN));
    robin->agregarAEscena(escena);
    restringirALimites(robin);

    crearGuardian();

    actualizarHUD(robin->obtenerVida(), robin->obtenerVidaMaxima(),
                  robin->obtenerEnergia(), robin->obtenerEnergiaMaxima());

    mostrarAviso("Dificultad: " + nombreDificultad(guardian->obtenerDificultad()));
    GestorAudio::voz(GestorAudio::Voz::Vamos);
}

void Nivel1::actualizar(double dt, const EstadoTeclado &teclas)
{
    if (robin == nullptr)
        return;

    const bool bloqueado = dialogoAbierto() || hanaActiva || finalPendiente || fundiendo
                           || finalizado;

    const int ejeX = bloqueado ? 0 : int(teclas.derecha) - int(teclas.izquierda);
    const int ejeY = bloqueado ? 0 : int(teclas.abajo) - int(teclas.arriba);

    const QPointF posicionAnterior = robin->obtenerPosicion();

    robin->establecerIntencionMovimiento(ejeX, ejeY);
    robin->actualizar(dt);

    std::vector<QRectF> obstaculos;
    if (guardian != nullptr)
        obstaculos.push_back(guardian->obtenerCajaPies(guardian->obtenerPosicion()));
    resolverColisiones(robin, posicionAnterior, obstaculos);
    restringirALimites(robin);

    if (!dialogoAbierto())
        actualizarGuardian(dt);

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
    if (dialogoAbierto())
    {
        if (accion == Accion::Interactuar)
            avanzarDialogo();
        return;
    }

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

void Nivel1::corregirProfundidades()
{
    for (const AjusteProfundidad &ajuste : AJUSTES_PROFUNDIDAD)
        fijarProfundidadObjeto(ajuste.idTiled, ajuste.profundidad);
}

void Nivel1::crearTablillas()
{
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

    for (int columna = 1; columna <= 4; ++columna)
    {
        const QString ruta = QString(":/recursos/nivel1/objetos/puerta/f01_c%1.png")
                                 .arg(columna, 2, 10, QChar('0'));
        fotogramasPuerta.push_back(prepararImagenParaObjeto(ruta, *puerta));
    }
}

void Nivel1::prepararEfectos()
{
    std::vector<QString> rutas;
    for (int fila = 1; fila <= 2; ++fila)
        for (int columna = 1; columna <= 3; ++columna)
            rutas.push_back(QString(":/recursos/nivel1/efectos/hana_interaccion/f%1_c%2.png")
                                .arg(fila, 2, 10, QChar('0'))
                                .arg(columna, 2, 10, QChar('0')));
    animacionHana = normalizarFotogramas(rutas, TAMANIO_EFECTO_HANA, false, -1);

    efectoHana = new QGraphicsPixmapItem();
    efectoHana->setOffset(-animacionHana.anclaCentro);
    efectoHana->setZValue(Profundidad::PRIMER_PLANO - 1);
    efectoHana->setVisible(false);
    agregarElemento(efectoHana);

    rutas.clear();
    for (int columna = 1; columna <= 6; ++columna)
        rutas.push_back(QString(":/recursos/nivel1/efectos/hana_ataque/f01_c%1.png")
                            .arg(columna, 2, 10, QChar('0')));
    animacionAtaqueHana = normalizarFotogramas(rutas, ALTO_EFECTO_ATAQUE_HANA, false, -1);

    efectoAtaqueHana = new QGraphicsPixmapItem();
    efectoAtaqueHana->setOffset(-animacionAtaqueHana.anclaBase);
    efectoAtaqueHana->setZValue(Profundidad::PRIMER_PLANO - 1);
    efectoAtaqueHana->setVisible(false);
    agregarElemento(efectoAtaqueHana);
}

void Nivel1::prepararFundido()
{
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

void Nivel1::interactuar()
{
    const QPointF pies = robin->obtenerPosicion();

    for (const Tablilla &tablilla : tablillas)
    {
        if (QLineF(pies, tablilla.punto).length() <= RADIO_INTERACCION)
        {
            hablarRobin(RETRATO_LUPA, {"La inscripción de la tablilla dice:\n"
                                       + tablilla.inscripcion});
            GestorAudio::voz(GestorAudio::Voz::YaVeo);
            return;
        }
    }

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
    }
}

void Nivel1::atacar()
{
    if (!robin->iniciarAtaque())
        return;

    if (guardian == nullptr || guardian->estaDerrotado())
        return;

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

    if (!guardianObjetivo && pilarObjetivo != nullptr && bloqueoPilares > 0.0)
    {
        mostrarAviso(QString("Los pilares no responden: %1 s").arg(bloqueoPilares, 0, 'f', 1));
        return;
    }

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
        puntoImpactoHana = guardian->obtenerPosicion();
        efectoAtaqueHana->setPixmap(animacionAtaqueHana.fotogramas.front());
        efectoAtaqueHana->setPos(puntoImpactoHana);
        efectoAtaqueHana->setVisible(true);
        GestorAudio::efecto(GestorAudio::Efecto::AtaqueEspecial);
        fotogramaAtaqueHana = 0;
        tiempoAtaqueHana = 0.0;
        danioHanaAplicado = false;
        ataqueHanaActivo = true;
        return;
    }

    const QPointF base = pilarObjetivo->obtenerPuntoInteraccion();
    efectoHana->setPixmap(animacionHana.fotogramas.front());
    efectoHana->setPos(base.x(), base.y() - 60.0);
    efectoHana->setVisible(true);
    GestorAudio::efecto(GestorAudio::Efecto::HanaHana);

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
        GestorAudio::efecto(GestorAudio::Efecto::Pilar);
        GestorAudio::voz(GestorAudio::Voz::Oh);
        break;

    case ResultadoPuzzle::Completado:
        pilar->activar();
        iniciarAperturaPuerta();
        hablarRobin(RETRATO_ALEGRE,
                    {"¡Los tres pilares brillan a la vez!",
                     "Se escucha piedra moviéndose... La puerta del templo se está abriendo."});
        GestorAudio::efecto(GestorAudio::Efecto::Pilar);
        GestorAudio::voz(GestorAudio::Voz::Logro);
        break;

    case ResultadoPuzzle::Incorrecto:

        for (Pilar *cada : pilares)
        {
            cada->desactivar();
            cada->iniciarDestello();
        }
        bloqueoPilares = BLOQUEO_PILARES;
        GestorAudio::efecto(GestorAudio::Efecto::ErrorAcertijo);
        robin->reducirEnergia(PENALIZACION_ENERGIA);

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
    if (!entradaAnunciada && nivelCompletado())
    {
        entradaAnunciada = true;
        mostrarAviso("La entrada del templo está despejada");
    }
}

void Nivel1::actualizarGuardian(double dt)
{
    if (guardian == nullptr)
        return;

    const QPointF anterior = guardian->obtenerPosicion();

    guardian->percibir(robin->obtenerPosicion(), robin->estaVivo() && !robin->esInvulnerable());
    guardian->razonar();
    guardian->actualizar(dt);

    const std::vector<QRectF> obstaculos = {robin->obtenerCajaPies(robin->obtenerPosicion())};
    resolverColisiones(guardian, anterior, obstaculos);
    restringirALimites(guardian);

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
        GestorAudio::voz(GestorAudio::Voz::Sorpresa);
        comprobarFinNivel();
    }
}

void Nivel1::buscarDesvioGuardian()
{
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

    robin->reaparecer(obtenerPuntoAparicion(APARICION_ROBIN));
    if (guardian != nullptr && !guardian->estaDerrotado())
        guardian->restablecer();

    hablarRobin(RETRATO_PREOCUPADA,
                {"Uf... tuve que retirarme para recuperar fuerzas.",
                 "Esta vez observaré mejor los movimientos del guardián."});
}

void Nivel1::iniciarAperturaPuerta()
{
    GestorAudio::efecto(GestorAudio::Efecto::Puerta);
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

        if (fotogramaAtaqueHana == FOTOGRAMA_IMPACTO_HANA && !danioHanaAplicado)
        {
            danioHanaAplicado = true;
            if (guardian != nullptr && !guardian->estaDerrotado())
            {
                const double distancia = QLineF(guardian->obtenerPosicion(), puntoImpactoHana).length();
                if (distancia <= RADIO_IMPACTO_HANA)
                {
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

    if (!umbralLiberado)
    {
        umbralLiberado = true;
        QRectF hueco = eliminarColisionesDentroDe(puerta->rectangulo.adjusted(-2.0, -2.0, 2.0, 2.0));
        if (hueco.isEmpty())
            hueco = QRectF(puerta->rectangulo.left(), puerta->rectangulo.top(),
                           puerta->rectangulo.width(), puerta->baseVisible.y() - puerta->rectangulo.top());

        zonaUmbral = QRectF(hueco.left() + MARGEN_LATERAL_UMBRAL,
                            hueco.bottom() - PROFUNDIDAD_UMBRAL,
                            hueco.width() - 2.0 * MARGEN_LATERAL_UMBRAL,
                            ALTO_ZONA_UMBRAL);

        puerta->sprite->setZValue(zonaUmbral.top() - 1.0);
    }

    if (zonaUmbral.contains(pies))
    {
        robin->detener();
        hablarRobin(RETRATO_PENSATIVA,
                    {"Estas inscripciones… Hay algo más bajo estas ruinas. Debo continuar."});
        GestorAudio::voz(GestorAudio::Voz::Oh);
        finalPendiente = true;
    }
}

void Nivel1::actualizarFinal(double dt)
{
    if (finalPendiente && !dialogoAbierto())
    {
        finalPendiente = false;
        fundiendo = true;
        tiempoFundido = 0.0;
        fundido->setVisible(true);
    }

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

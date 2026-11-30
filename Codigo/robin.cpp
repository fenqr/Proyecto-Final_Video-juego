#include "robin.h"

#include <QGraphicsPixmapItem>
#include <QtMath>
#include <algorithm>

namespace
{
// Valores provisionales (pendientes de balance).
constexpr int VIDA_INICIAL = 100;
constexpr double RAPIDEZ_INICIAL = 150.0;      // px/s
constexpr double ENERGIA_MAXIMA = 100.0;
constexpr double RECUPERACION_ENERGIA = 5.0;   // por segundo
constexpr double RETRASO_RECUPERACION = 3.0;   // s sin consumir antes de regenerar
constexpr double ENFRIAMIENTO_ESPECIAL = 4.0;  // s entre usos de Hana Hana

// Combate
constexpr double ENFRIAMIENTO_ATAQUE = 0.45;   // s entre ataques básicos
constexpr double INVULNERABILIDAD = 0.9;       // s tras recibir un golpe

// Apariencia
constexpr double ALTURA_VISIBLE = 64.0;        // altura real de Robin en la escena, px
const Qt::TransformationMode MODO_ESCALADO = Qt::FastTransformation;   // pixel art nítido
constexpr double SEGUNDOS_REPOSO = 0.25;       // sin efecto mientras el reposo sea estático
constexpr double SEGUNDOS_CAMINAR = 0.12;      // por fotograma
constexpr double SEGUNDOS_ATAQUE = 0.08;
constexpr double SEGUNDOS_ESPECIAL = 0.08;
constexpr double SEGUNDOS_HERIDA = 0.15;
constexpr double SEGUNDOS_DERROTA = 0.16;

const QString CARPETA_REPOSO = ":/recursos/nivel1/robin/reposo";
const QString CARPETA_CAMINAR = ":/recursos/nivel1/robin/caminar";
const QString CARPETA_CAMINAR_ARRIBA = ":/recursos/nivel1/robin/caminar_arriba";
const QString CARPETA_ATAQUE = ":/recursos/nivel1/robin/ataque";
const QString CARPETA_ESPECIAL = ":/recursos/nivel1/robin/especial";
const QString CARPETA_DANIO = ":/recursos/nivel1/robin/danio_derrota";

// ---- Modo lateral (nivel 2) ----------------------------------------------
constexpr double RAPIDEZ_LATERAL = 220.0;      // px/s
constexpr double GRAVEDAD = 900.0;             // px/s²
constexpr double IMPULSO_SALTO = 480.0;        // px/s hacia arriba
constexpr double VELOCIDAD_CAIDA_MAXIMA = 720.0;   // px/s (evita atravesar bloques)
// Margen para saltar justo después de salir de un borde (sigue siendo un
// único salto: no permite saltar de nuevo en el aire).
constexpr double MARGEN_SALTO_BORDE = 0.08;    // s
constexpr double DURACION_ATERRIZAJE = 0.10;   // s que se muestra la pose de caída

const QString CARPETA_MOVIMIENTO_LATERAL = ":/recursos/nivel2/robin/movimiento";
const QString CARPETA_SALTO_LATERAL = ":/recursos/nivel2/robin/salto";
const QString CARPETA_COMBATE_LATERAL = ":/recursos/nivel2/robin/combate";
// combate (lienzo 341x512): el sombrero mide 140 px frente a los 160 px de
// "movimiento", así que se dibuja 160/140 veces más grande para que Robin
// conserve sus 64 px.
constexpr double ESCALA_RELATIVA_COMBATE = 160.0 / 140.0;
constexpr double SEGUNDOS_ATAQUE_LATERAL = 0.07;     // 6 fotogramas = 0,42 s
constexpr double SEGUNDOS_ESPECIAL_LATERAL = 0.09;   // 6 fotogramas = 0,54 s
constexpr double SEGUNDOS_HERIDA_LATERAL = 0.07;     // 6 fotogramas = 0,42 s
constexpr double SEGUNDOS_DERROTA_LATERAL = 0.14;

// Medidas de los PNG del nivel 2 (para conservar las proporciones):
//   movimiento (lienzo 400x670): Robin de pie mide 543 px de alto.
//   salto (lienzo 239x234): el sombrero mide 69,5 px de ancho frente a los
//   160 px de "movimiento", es decir, el dibujo está a 1/2,30 de su escala.
constexpr double ALTURA_PNG_REPOSO_LATERAL = 543.0;
constexpr double ESCALA_RELATIVA_SALTO = 160.0 / 69.5;
constexpr double SEGUNDOS_REPOSO_LATERAL = 0.18;
constexpr double SEGUNDOS_CORRER_LATERAL = 0.09;

// danio_derrota usa nombres fNN.png (una sola fila).
std::vector<QString> rutasDanio(int primero, int ultimo)
{
    std::vector<QString> rutas;
    for (int i = primero; i <= ultimo; ++i)
        rutas.push_back(QString("%1/f%2.png").arg(CARPETA_DANIO).arg(i, 2, 10, QChar('0')));
    return rutas;
}
}

Robin::Robin()
    : Personaje(VIDA_INICIAL, RAPIDEZ_INICIAL),
      ejeX(0),
      ejeY(0),
      orientacion(Direccion::Abajo),
      energia(ENERGIA_MAXIMA),
      energiaMaxima(ENERGIA_MAXIMA),
      estado(EstadoRobin::Normal),
      tiempoEstado(0.0),
      enfriamientoAtaque(0.0),
      enfriamientoEspecial(0.0),
      tiempoDesdeConsumo(RETRASO_RECUPERACION),
      tiempoInvulnerable(0.0),
      modoLateral(false),
      enSuelo(false),
      saltoUsado(false),
      tiempoEnAire(0.0),
      tiempoDesdeAterrizaje(DURACION_ATERRIZAJE)
{
    cargarAnimaciones();
    reproducirAnimacion(&reposoAbajo, false);
}

void Robin::cargarAnimaciones()
{
    // Movimiento (identificado en las hojas numeradas):
    //   reposo  f01_c01 frente, f02_c01 espaldas, f03_c01 perfil derecha
    //   caminar f01 frente, f03 perfil derecha; caminar_arriba f01 espaldas
    reposoAbajo  = cargarAnimacion(rutasDeFila(CARPETA_REPOSO, 1, 1, 1),
                                   ALTURA_VISIBLE, SEGUNDOS_REPOSO, MODO_ESCALADO);
    reposoArriba = cargarAnimacion(rutasDeFila(CARPETA_REPOSO, 2, 1, 1),
                                   ALTURA_VISIBLE, SEGUNDOS_REPOSO, MODO_ESCALADO);
    reposoLado   = cargarAnimacion(rutasDeFila(CARPETA_REPOSO, 3, 1, 1),
                                   ALTURA_VISIBLE, SEGUNDOS_REPOSO, MODO_ESCALADO);
    caminarAbajo = cargarAnimacion(rutasDeFila(CARPETA_CAMINAR, 1, 1, 4),
                                   ALTURA_VISIBLE, SEGUNDOS_CAMINAR, MODO_ESCALADO);
    caminarLado  = cargarAnimacion(rutasDeFila(CARPETA_CAMINAR, 3, 1, 4),
                                   ALTURA_VISIBLE, SEGUNDOS_CAMINAR, MODO_ESCALADO);
    caminarArriba = cargarAnimacion(rutasDeFila(CARPETA_CAMINAR_ARRIBA, 1, 1, 4),
                                    ALTURA_VISIBLE, SEGUNDOS_CAMINAR, MODO_ESCALADO);

    // Tamaño lógico para los límites: solo las animaciones de movimiento
    // (la pose tendida de la derrota no debe ensancharlo).
    double ancho = 0.0;
    double alto = 0.0;
    const Animacion *movimiento[] = {&reposoAbajo, &reposoArriba, &reposoLado,
                                     &caminarAbajo, &caminarLado, &caminarArriba};
    for (const Animacion *animacion : movimiento)
    {
        ancho = std::max(ancho, animacion->tamanioMaximo.width());
        alto = std::max(alto, animacion->tamanioMaximo.height());
    }
    establecerTamanio(QSizeF(ancho, alto));

    // Combate (hoja "ataque": en cada fila c01 frente, c02-c03 golpe, c04 espaldas):
    //   f04_c01-c04 golpe de perfil hacia la derecha
    //   f02_c01-c03 golpe de frente
    //   f01_c04 / f03_c04 de espaldas
    ataqueLado = cargarAnimacion(rutasDeFila(CARPETA_ATAQUE, 4, 1, 4),
                                 ALTURA_VISIBLE, SEGUNDOS_ATAQUE, MODO_ESCALADO);
    ataqueFrente = cargarAnimacion(rutasDeFila(CARPETA_ATAQUE, 2, 1, 3),
                                   ALTURA_VISIBLE, SEGUNDOS_ATAQUE, MODO_ESCALADO);
    ataqueEspalda = cargarAnimacion({CARPETA_ATAQUE + "/f01_c04.png",
                                     CARPETA_ATAQUE + "/f03_c04.png"},
                                    ALTURA_VISIBLE, SEGUNDOS_ATAQUE * 2, MODO_ESCALADO);
    // especial f01_c01-c07: brazos cruzados con pétalos (Hana Hana no Mi)
    especial = cargarAnimacion(rutasDeFila(CARPETA_ESPECIAL, 1, 1, 7),
                               ALTURA_VISIBLE, SEGUNDOS_ESPECIAL, MODO_ESCALADO);
    // danio_derrota f01-f02 golpe recibido, f03-f07 caída
    herida = cargarAnimacion(rutasDanio(1, 2), ALTURA_VISIBLE, SEGUNDOS_HERIDA, MODO_ESCALADO);
    derrota = cargarAnimacion(rutasDanio(3, 7), ALTURA_VISIBLE, SEGUNDOS_DERROTA, MODO_ESCALADO);
}

void Robin::establecerIntencionMovimiento(int nuevoEjeX, int nuevoEjeY)
{
    // Durante un ataque, el poder, un golpe recibido o la derrota no se mueve.
    if (estado != EstadoRobin::Normal)
    {
        nuevoEjeX = 0;
        nuevoEjeY = 0;
    }

    // Se limita cada eje a -1, 0 o 1.
    ejeX = (nuevoEjeX > 0) - (nuevoEjeX < 0);
    ejeY = (nuevoEjeY > 0) - (nuevoEjeY < 0);

    calcularVelocidad();
    actualizarOrientacion();
}

void Robin::detener()
{
    ejeX = 0;
    ejeY = 0;
    velocidad = QPointF(0.0, 0.0);
}

void Robin::actualizar(double dt)
{
    // La energía se recupera progresivamente, pero solo después de pasar
    // RETRASO_RECUPERACION segundos desde el último consumo.
    tiempoDesdeConsumo += dt;
    if (estado != EstadoRobin::Derrotada && tiempoDesdeConsumo >= RETRASO_RECUPERACION)
        energia = std::min(energiaMaxima, energia + RECUPERACION_ENERGIA * dt);

    enfriamientoAtaque = std::max(0.0, enfriamientoAtaque - dt);
    enfriamientoEspecial = std::max(0.0, enfriamientoEspecial - dt);
    tiempoInvulnerable = std::max(0.0, tiempoInvulnerable - dt);
    tiempoEstado += dt;
    tiempoDesdeAterrizaje += dt;

    // Las acciones temporales terminan al acabar su animación.
    if ((estado == EstadoRobin::Atacando && tiempoEstado >= duracion(animacionAtaqueActual()))
        || (estado == EstadoRobin::Especial && tiempoEstado >= duracion(animacionEspecialActual()))
        || (estado == EstadoRobin::Herida && tiempoEstado >= duracion(animacionHeridaActual())))
    {
        cambiarEstado(EstadoRobin::Normal);
    }

    // En modo lateral el nivel ya movió a Robin con su paso físico fijo.
    if (!modoLateral)
        desplazar(dt);
    seleccionarAnimacion();

    // La derrota se queda en su último fotograma.
    const Animacion &animacionDerrota = animacionDerrotaActual();
    if (estado != EstadoRobin::Derrotada
        || tiempoEstado < duracion(animacionDerrota) - animacionDerrota.segundosPorFotograma)
    {
        avanzarAnimacion(dt);
    }

    // Parpadeo mientras es invulnerable.
    if (sprite != nullptr)
    {
        const bool oculto = tiempoInvulnerable > 0.0 && estado != EstadoRobin::Derrotada
                            && int(tiempoInvulnerable * 12) % 2 == 0;
        sprite->setOpacity(oculto ? 0.35 : 1.0);
    }

    sincronizarSprite();
}

Direccion Robin::obtenerOrientacion() const
{
    return orientacion;
}

QPointF Robin::obtenerVectorOrientacion() const
{
    switch (orientacion)
    {
    case Direccion::Arriba:    return QPointF(0, -1);
    case Direccion::Abajo:     return QPointF(0, 1);
    case Direccion::Izquierda: return QPointF(-1, 0);
    case Direccion::Derecha:   return QPointF(1, 0);
    }
    return QPointF(0, 1);
}

bool Robin::estaEnMovimiento() const
{
    return ejeX != 0 || ejeY != 0;
}

double Robin::obtenerEnergia() const
{
    return energia;
}

double Robin::obtenerEnergiaMaxima() const
{
    return energiaMaxima;
}

bool Robin::consumirEnergia(double cantidad)
{
    if (cantidad > energia)
        return false;

    energia -= cantidad;
    tiempoDesdeConsumo = 0.0;
    return true;
}

void Robin::reducirEnergia(double cantidad)
{
    if (cantidad <= 0.0)
        return;

    energia = std::max(0.0, energia - cantidad);
    tiempoDesdeConsumo = 0.0;   // cuenta como gasto: la regeneración espera de nuevo
}

bool Robin::puedeActuar() const
{
    return estado == EstadoRobin::Normal;
}

bool Robin::iniciarAtaque()
{
    if (estado != EstadoRobin::Normal || enfriamientoAtaque > 0.0)
        return false;

    enfriamientoAtaque = ENFRIAMIENTO_ATAQUE;
    cambiarEstado(EstadoRobin::Atacando);
    detenerAccion();
    return true;
}

void Robin::iniciarEspecial()
{
    enfriamientoEspecial = ENFRIAMIENTO_ESPECIAL;
    cambiarEstado(EstadoRobin::Especial);
    detenerAccion();
}

bool Robin::especialEnEnfriamiento() const
{
    return enfriamientoEspecial > 0.0;
}

double Robin::obtenerEnfriamientoEspecial() const
{
    return enfriamientoEspecial;
}

void Robin::recibirGolpe(int danio, bool ignorarInvulnerabilidad)
{
    if (estado == EstadoRobin::Derrotada
        || (tiempoInvulnerable > 0.0 && !ignorarInvulnerabilidad))
        return;

    recibirDanio(danio);
    tiempoInvulnerable = INVULNERABILIDAD;
    detenerAccion();
    cambiarEstado(estaVivo() ? EstadoRobin::Herida : EstadoRobin::Derrotada);
}

bool Robin::esInvulnerable() const
{
    return tiempoInvulnerable > 0.0;
}

EstadoRobin Robin::obtenerEstado() const
{
    return estado;
}

bool Robin::animacionDerrotaTerminada() const
{
    return estado == EstadoRobin::Derrotada
           && tiempoEstado >= duracion(animacionDerrotaActual()) + 0.6;
}

void Robin::reaparecer(const QPointF &posicionInicial)
{
    vida = vidaMaxima;
    energia = energiaMaxima;
    enfriamientoEspecial = 0.0;
    tiempoDesdeConsumo = RETRASO_RECUPERACION;
    tiempoInvulnerable = INVULNERABILIDAD;
    orientacion = modoLateral ? Direccion::Derecha : Direccion::Arriba;
    detener();
    cambiarEstado(EstadoRobin::Normal);
    if (modoLateral)
        reiniciarFisicaLateral();
    establecerPosicion(posicionInicial);
}

void Robin::cambiarEstado(EstadoRobin nuevo)
{
    estado = nuevo;
    tiempoEstado = 0.0;
}

double Robin::duracion(const Animacion &animacion) const
{
    return animacion.segundosPorFotograma * double(animacion.fotogramas.size());
}

void Robin::calcularVelocidad()
{
    if (ejeX == 0 && ejeY == 0)
    {
        velocidad = QPointF(0.0, 0.0);
        return;
    }

    // Normalización: en diagonal la rapidez sigue siendo 150 px/s.
    const double longitud = qSqrt(double(ejeX * ejeX + ejeY * ejeY));
    velocidad = QPointF(ejeX / longitud, ejeY / longitud) * rapidez;
}

void Robin::actualizarOrientacion()
{
    // Si está quieta conserva la última orientación.
    // En diagonal prevalece la dirección horizontal.
    if (ejeX > 0)
        orientacion = Direccion::Derecha;
    else if (ejeX < 0)
        orientacion = Direccion::Izquierda;
    else if (ejeY > 0)
        orientacion = Direccion::Abajo;
    else if (ejeY < 0)
        orientacion = Direccion::Arriba;
}

void Robin::seleccionarAnimacion()
{
    const bool izquierda = orientacion == Direccion::Izquierda;

    if (modoLateral)
    {
        // Vista lateral: todas las acciones usan los dibujos de perfil del nivel 2.
        switch (estado)
        {
        case EstadoRobin::Atacando:  reproducirAnimacion(&ataqueLateral, izquierda); return;
        case EstadoRobin::Especial:  reproducirAnimacion(&especialLateral, izquierda); return;
        case EstadoRobin::Herida:    reproducirAnimacion(&heridaLateral, izquierda); return;
        case EstadoRobin::Derrotada: reproducirAnimacion(&derrotaLateral, izquierda); return;
        case EstadoRobin::Normal:    seleccionarAnimacionLateral(); return;
        }
    }

    switch (estado)
    {
    case EstadoRobin::Atacando:
        if (orientacion == Direccion::Abajo)
            reproducirAnimacion(&ataqueFrente, false);
        else if (orientacion == Direccion::Arriba)
            reproducirAnimacion(&ataqueEspalda, false);
        else
            reproducirAnimacion(&ataqueLado, izquierda);
        return;

    case EstadoRobin::Especial:
        reproducirAnimacion(&especial, false);
        return;

    case EstadoRobin::Herida:
        reproducirAnimacion(&herida, izquierda);
        return;

    case EstadoRobin::Derrotada:
        reproducirAnimacion(&derrota, izquierda);
        return;

    case EstadoRobin::Normal:
        break;
    }

    if (modoLateral)
    {
        seleccionarAnimacionLateral();
        return;
    }

    const bool enMovimiento = estaEnMovimiento();

    switch (orientacion)
    {
    case Direccion::Abajo:
        reproducirAnimacion(enMovimiento ? &caminarAbajo : &reposoAbajo, false);
        break;

    case Direccion::Arriba:
        reproducirAnimacion(enMovimiento ? &caminarArriba : &reposoArriba, false);
        break;

    case Direccion::Derecha:
        reproducirAnimacion(enMovimiento ? &caminarLado : &reposoLado, false);
        break;

    case Direccion::Izquierda:
        reproducirAnimacion(enMovimiento ? &caminarLado : &reposoLado, true);
        break;
    }
}

// ===========================================================================
// Modo lateral (nivel 2)
// ===========================================================================

void Robin::activarModoLateral()
{
    if (modoLateral)
        return;

    // movimiento f01_c01-c06: reposo (respiración); f02_c01-c06: correr.
    // Ambas filas comparten lienzo y escala: Robin de pie mide 64 px.
    const double factor = ALTURA_VISIBLE / ALTURA_PNG_REPOSO_LATERAL;
    reposoLateral = cargarAnimacionEscalada(rutasDeFila(CARPETA_MOVIMIENTO_LATERAL, 1, 1, 6),
                                            factor, SEGUNDOS_REPOSO_LATERAL, MODO_ESCALADO, false);
    correrLateral = cargarAnimacionEscalada(rutasDeFila(CARPETA_MOVIMIENTO_LATERAL, 2, 1, 6),
                                            factor, SEGUNDOS_CORRER_LATERAL, MODO_ESCALADO, false);

    // salto f01_c01-c06: preparación, impulso, subida, punto alto, caída y
    // aterrizaje. Cada pose es una animación de un fotograma; se elige según
    // la velocidad vertical. Misma escala que el resto (ver medidas arriba).
    const std::vector<QString> rutasSalto = rutasDeFila(CARPETA_SALTO_LATERAL, 1, 1, 6);
    for (std::size_t i = 0; i < posesSalto.size(); ++i)
    {
        posesSalto[i] = cargarAnimacionEscalada({rutasSalto[i]}, factor * ESCALA_RELATIVA_SALTO,
                                                1.0, MODO_ESCALADO, true);
    }

    // combate f01-f04: ataque, Hana Hana, herida y derrota (de perfil).
    const double factorCombate = factor * ESCALA_RELATIVA_COMBATE;
    ataqueLateral = cargarAnimacionEscalada(rutasDeFila(CARPETA_COMBATE_LATERAL, 1, 1, 6),
                                            factorCombate, SEGUNDOS_ATAQUE_LATERAL,
                                            MODO_ESCALADO, false);
    especialLateral = cargarAnimacionEscalada(rutasDeFila(CARPETA_COMBATE_LATERAL, 2, 1, 6),
                                              factorCombate, SEGUNDOS_ESPECIAL_LATERAL,
                                              MODO_ESCALADO, false);
    heridaLateral = cargarAnimacionEscalada(rutasDeFila(CARPETA_COMBATE_LATERAL, 3, 1, 6),
                                            factorCombate, SEGUNDOS_HERIDA_LATERAL,
                                            MODO_ESCALADO, false);
    derrotaLateral = cargarAnimacionEscalada(rutasDeFila(CARPETA_COMBATE_LATERAL, 4, 1, 6),
                                             factorCombate, SEGUNDOS_DERROTA_LATERAL,
                                             MODO_ESCALADO, false);

    modoLateral = true;
    rapidez = RAPIDEZ_LATERAL;
    orientacion = Direccion::Derecha;
    detener();
    reiniciarFisicaLateral();
    seleccionarAnimacion();
}

bool Robin::enModoLateral() const
{
    return modoLateral;
}

void Robin::establecerIntencionLateral(int nuevoEjeX)
{
    if (estado != EstadoRobin::Normal)
        nuevoEjeX = 0;

    ejeX = (nuevoEjeX > 0) - (nuevoEjeX < 0);
    ejeY = 0;
    velocidad.setX(ejeX * RAPIDEZ_LATERAL);   // la componente vertical la lleva la gravedad
    actualizarOrientacion();
}

void Robin::aplicarGravedad(double dt)
{
    velocidad.setY(std::min(VELOCIDAD_CAIDA_MAXIMA, velocidad.y() + GRAVEDAD * dt));
    if (!enSuelo)
        tiempoEnAire += dt;
}

bool Robin::saltar()
{
    // Un solo salto: desde el suelo o en el margen breve tras dejar un borde.
    const bool puede = enSuelo || (!saltoUsado && tiempoEnAire <= MARGEN_SALTO_BORDE);
    if (!puede || estado != EstadoRobin::Normal)
        return false;

    velocidad.setY(-IMPULSO_SALTO);
    enSuelo = false;
    saltoUsado = true;
    return true;
}

void Robin::aterrizar()
{
    if (!enSuelo)
        tiempoDesdeAterrizaje = 0.0;

    enSuelo = true;
    saltoUsado = false;
    tiempoEnAire = 0.0;
    if (velocidad.y() > 0.0)
        velocidad.setY(0.0);
}

void Robin::dejarSuelo()
{
    enSuelo = false;
}

void Robin::golpearTecho()
{
    if (velocidad.y() < 0.0)
        velocidad.setY(0.0);
}

bool Robin::estaEnSuelo() const
{
    return enSuelo;
}

void Robin::reiniciarFisicaLateral()
{
    velocidad = QPointF(0.0, 0.0);
    enSuelo = false;
    saltoUsado = true;            // no puede saltar hasta tocar el suelo
    tiempoEnAire = 0.0;
    tiempoDesdeAterrizaje = DURACION_ATERRIZAJE;
}

void Robin::seleccionarAnimacionLateral()
{
    // Los dibujos miran a la derecha; a la izquierda se reflejan.
    const bool izquierda = orientacion == Direccion::Izquierda;

    if (!enSuelo)
    {
        // Pose según la velocidad vertical (negativa = sube).
        const double vy = velocidad.y();
        std::size_t pose = 4;                  // c05 cayendo
        if (vy < -300.0)
            pose = 1;                          // c02 impulso
        else if (vy < -90.0)
            pose = 2;                          // c03 subiendo
        else if (vy < 120.0)
            pose = 3;                          // c04 punto más alto
        reproducirAnimacion(&posesSalto[pose], izquierda);
        return;
    }

    if (tiempoDesdeAterrizaje < DURACION_ATERRIZAJE)
    {
        reproducirAnimacion(&posesSalto[5], izquierda);   // c06 aterrizaje
        return;
    }

    reproducirAnimacion(ejeX != 0 ? &correrLateral : &reposoLateral, izquierda);
}

const Animacion &Robin::animacionAtaqueActual() const
{
    if (modoLateral)
        return ataqueLateral;
    return orientacion == Direccion::Abajo ? ataqueFrente
           : orientacion == Direccion::Arriba ? ataqueEspalda : ataqueLado;
}

const Animacion &Robin::animacionEspecialActual() const
{
    return modoLateral ? especialLateral : especial;
}

const Animacion &Robin::animacionHeridaActual() const
{
    return modoLateral ? heridaLateral : herida;
}

const Animacion &Robin::animacionDerrotaActual() const
{
    return modoLateral ? derrotaLateral : derrota;
}

void Robin::detenerAccion()
{
    // En vista lateral solo se frena el avance: la gravedad sigue actuando
    // (si estaba en el aire, termina de caer).
    if (modoLateral)
    {
        ejeX = 0;
        ejeY = 0;
        velocidad.setX(0.0);
        return;
    }
    detener();
}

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
      tiempoInvulnerable(0.0)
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

    // Las acciones temporales terminan al acabar su animación.
    if ((estado == EstadoRobin::Atacando && tiempoEstado >= duracion(
             orientacion == Direccion::Abajo ? ataqueFrente
             : orientacion == Direccion::Arriba ? ataqueEspalda : ataqueLado))
        || (estado == EstadoRobin::Especial && tiempoEstado >= duracion(especial))
        || (estado == EstadoRobin::Herida && tiempoEstado >= duracion(herida)))
    {
        cambiarEstado(EstadoRobin::Normal);
    }

    desplazar(dt);
    seleccionarAnimacion();

    // La derrota se queda en su último fotograma.
    if (estado != EstadoRobin::Derrotada
        || tiempoEstado < duracion(derrota) - derrota.segundosPorFotograma)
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
    detener();
    return true;
}

void Robin::iniciarEspecial()
{
    enfriamientoEspecial = ENFRIAMIENTO_ESPECIAL;
    cambiarEstado(EstadoRobin::Especial);
    detener();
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
    detener();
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
    return estado == EstadoRobin::Derrotada && tiempoEstado >= duracion(derrota) + 0.6;
}

void Robin::reaparecer(const QPointF &posicionInicial)
{
    vida = vidaMaxima;
    energia = energiaMaxima;
    enfriamientoEspecial = 0.0;
    tiempoDesdeConsumo = RETRASO_RECUPERACION;
    tiempoInvulnerable = INVULNERABILIDAD;
    orientacion = Direccion::Arriba;
    detener();
    cambiarEstado(EstadoRobin::Normal);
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

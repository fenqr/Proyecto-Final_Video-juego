#include "roca.h"

#include <QGraphicsPixmapItem>
#include <QGraphicsScene>
#include <QtMath>
#include <algorithm>

namespace
{
constexpr double VELOCIDAD_MINIMA_REBOTE = 90.0;   // px/s: por debajo ya no rebota
constexpr int REBOTES_MAXIMOS = 4;
constexpr double ROZAMIENTO_SUELO = 0.75;           // conserva parte de la velocidad horizontal
constexpr double ESCALA_COLISION = 0.8;             // caja algo menor que el dibujo
constexpr double PROFUNDIDAD_ROCA = 8000.0;         // delante del escenario, detrás del primer plano
}

Roca::Roca(QGraphicsScene *escena, const QPixmap &imagen, const AnimacionEfecto *efecto,
           const QPointF &posicionInicial, const QPointF &velocidadInicial)
    : escena(escena),
      sprite(new QGraphicsPixmapItem(imagen)),
      efecto(efecto),
      posicion(posicionInicial),
      velocidad(velocidadInicial),
      radio(std::max(imagen.width(), imagen.height()) / 2.0),
      angulo(0.0),
      velocidadAngular(velocidadInicial.x() * 2.0),
      rebotes(0),
      estado(EstadoRoca::Cayendo),
      golpeoARobin(false),
      fotogramaEfecto(0),
      tiempoEfecto(0.0)
{
    // El sprite gira alrededor de su centro.
    sprite->setOffset(-imagen.width() / 2.0, -imagen.height() / 2.0);
    sprite->setZValue(PROFUNDIDAD_ROCA);
    if (escena != nullptr)
        escena->addItem(sprite);
    sincronizarSprite();
}

Roca::~Roca()
{
    if (escena != nullptr && sprite->scene() == escena)
        escena->removeItem(sprite);
    delete sprite;
}

void Roca::aplicarGravedad(double dt)
{
    if (estado == EstadoRoca::Cayendo)
        velocidad.setY(velocidad.y() + GRAVEDAD * dt);
}

void Roca::avanzar(double dt)
{
    if (estado != EstadoRoca::Cayendo)
        return;

    posicion += velocidad * dt;
    angulo += velocidadAngular * dt;
    sincronizarSprite();
}

bool Roca::rebotarEnSuelo(double ySuelo)
{
    // Se apoya sobre la superficie y rebota con menos energía:
    //     vy' = -e · vy
    posicion.setY(ySuelo - radio * ESCALA_COLISION);
    velocidad.setY(-RESTITUCION * velocidad.y());
    velocidad.setX(velocidad.x() * ROZAMIENTO_SUELO);
    velocidadAngular *= ROZAMIENTO_SUELO;
    ++rebotes;
    sincronizarSprite();

    return qAbs(velocidad.y()) >= VELOCIDAD_MINIMA_REBOTE && rebotes < REBOTES_MAXIMOS;
}

void Roca::rebotarEnPared()
{
    velocidad.setX(-RESTITUCION * velocidad.x());
}

void Roca::romper()
{
    if (estado != EstadoRoca::Cayendo)
        return;

    estado = EstadoRoca::Rompiendose;
    fotogramaEfecto = 0;
    tiempoEfecto = 0.0;
    velocidad = QPointF(0.0, 0.0);

    if (efecto == nullptr || efecto->fotogramas.empty())
    {
        terminar();
        return;
    }

    // El efecto se dibuja sin giro, apoyado en el punto del impacto.
    sprite->setRotation(0.0);
    sprite->setPixmap(efecto->fotogramas.front());
    sprite->setOffset(efecto->desplazamientos.front());
    sprite->setPos(posicion.x(), posicion.y() + radio * ESCALA_COLISION);
}

void Roca::actualizarEfecto(double dt)
{
    if (estado != EstadoRoca::Rompiendose || efecto == nullptr)
        return;

    tiempoEfecto += dt;
    while (tiempoEfecto >= efecto->segundosPorFotograma)
    {
        tiempoEfecto -= efecto->segundosPorFotograma;
        ++fotogramaEfecto;
        if (fotogramaEfecto >= int(efecto->fotogramas.size()))
        {
            terminar();
            return;
        }
        sprite->setPixmap(efecto->fotogramas[std::size_t(fotogramaEfecto)]);
        sprite->setOffset(efecto->desplazamientos[std::size_t(fotogramaEfecto)]);
    }
}

void Roca::terminar()
{
    estado = EstadoRoca::Terminada;
    sprite->setVisible(false);
}

QRectF Roca::obtenerCaja() const
{
    const double r = radio * ESCALA_COLISION;
    return QRectF(posicion.x() - r, posicion.y() - r, 2.0 * r, 2.0 * r);
}

QPointF Roca::obtenerPosicion() const
{
    return posicion;
}

QPointF Roca::obtenerVelocidad() const
{
    return velocidad;
}

void Roca::establecerPosicion(const QPointF &nuevaPosicion)
{
    posicion = nuevaPosicion;
    sincronizarSprite();
}

EstadoRoca Roca::obtenerEstado() const
{
    return estado;
}

bool Roca::yaGolpeoARobin() const
{
    return golpeoARobin;
}

void Roca::marcarGolpeARobin()
{
    golpeoARobin = true;
}

void Roca::sincronizarSprite()
{
    if (estado != EstadoRoca::Cayendo)
        return;
    sprite->setPos(posicion);
    sprite->setRotation(angulo);
}

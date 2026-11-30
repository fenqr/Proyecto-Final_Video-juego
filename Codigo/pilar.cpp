#include "pilar.h"

#include <QColor>
#include <QGraphicsColorizeEffect>
#include <QGraphicsPixmapItem>
#include <QLineF>

namespace
{
constexpr double DURACION_DESTELLO = 0.6;   // s
}

Pilar::Pilar(Simbolo simbolo, QGraphicsPixmapItem *sprite,
             const QPixmap &imagenApagado, const QPixmap &imagenEncendido,
             const QPointF &puntoInteraccion, bool requiereHanaHana)
    : simbolo(simbolo),
      sprite(sprite),
      imagenApagado(imagenApagado),
      imagenEncendido(imagenEncendido),
      puntoInteraccion(puntoInteraccion),
      activo(false),
      necesitaHanaHana(requiereHanaHana),
      destello(nullptr),
      tiempoDestello(0.0)
{
    // El efecto colorea el sprite de rojo; empieza desactivado.
    if (sprite != nullptr)
    {
        destello = new QGraphicsColorizeEffect();
        destello->setColor(QColor(255, 40, 40));
        destello->setStrength(0.0);
        destello->setEnabled(false);
        sprite->setGraphicsEffect(destello);   // el sprite se queda con el efecto
    }
}

void Pilar::iniciarDestello()
{
    if (destello == nullptr)
        return;

    tiempoDestello = DURACION_DESTELLO;
    destello->setEnabled(true);
    destello->setStrength(0.9);
}

void Pilar::actualizar(double dt)
{
    if (destello == nullptr || tiempoDestello <= 0.0)
        return;

    tiempoDestello -= dt;
    if (tiempoDestello <= 0.0)
    {
        destello->setStrength(0.0);
        destello->setEnabled(false);
        return;
    }

    // Se desvanece de rojo intenso a normal.
    destello->setStrength(0.9 * tiempoDestello / DURACION_DESTELLO);
}

void Pilar::activar()
{
    activo = true;
    if (sprite != nullptr)
        sprite->setPixmap(imagenEncendido);
}

void Pilar::desactivar()
{
    activo = false;
    if (sprite != nullptr)
        sprite->setPixmap(imagenApagado);
}

bool Pilar::estaActivo() const
{
    return activo;
}

bool Pilar::requiereHanaHana() const
{
    return necesitaHanaHana;
}

Simbolo Pilar::obtenerSimbolo() const
{
    return simbolo;
}

QPointF Pilar::obtenerPuntoInteraccion() const
{
    return puntoInteraccion;
}

double Pilar::distanciaA(const QPointF &punto) const
{
    return QLineF(puntoInteraccion, punto).length();
}

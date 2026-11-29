#include "pilar.h"

#include <QGraphicsPixmapItem>
#include <QLineF>

Pilar::Pilar(Simbolo simbolo, QGraphicsPixmapItem *sprite,
             const QPixmap &imagenApagado, const QPixmap &imagenEncendido,
             const QPointF &puntoInteraccion, bool requiereHanaHana)
    : simbolo(simbolo),
      sprite(sprite),
      imagenApagado(imagenApagado),
      imagenEncendido(imagenEncendido),
      puntoInteraccion(puntoInteraccion),
      activo(false),
      necesitaHanaHana(requiereHanaHana)
{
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

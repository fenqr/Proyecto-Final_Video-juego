#include "nivel.h"
#include "personaje.h"

#include <QGraphicsItem>
#include <QGraphicsScene>
#include <QtGlobal>

Nivel::Nivel(QGraphicsScene *escena)
    : escena(escena),
      limites(0.0, 0.0, 0.0, 0.0)
{
}

Nivel::~Nivel()
{
    // Cada elemento se retira de la escena antes de liberarlo, así la escena
    // no conserva punteros inválidos ni los borra por segunda vez.
    for (QGraphicsItem *elemento : elementos)
    {
        if (elemento->scene() != nullptr)
            elemento->scene()->removeItem(elemento);
        delete elemento;
    }
    elementos.clear();
}

QRectF Nivel::obtenerLimites() const
{
    return limites;
}

void Nivel::agregarElemento(QGraphicsItem *elemento)
{
    if (elemento == nullptr)
        return;

    escena->addItem(elemento);
    elementos.push_back(elemento);
}

void Nivel::restringirALimites(Personaje *personaje) const
{
    if (personaje == nullptr)
        return;

    // La posición es el centro inferior del sprite.
    const QSizeF tamanio = personaje->obtenerTamanio();
    const double mitadAncho = tamanio.width() / 2.0;

    const double minX = limites.left() + mitadAncho;
    const double maxX = limites.right() - mitadAncho;
    const double minY = limites.top() + tamanio.height();
    const double maxY = limites.bottom();

    QPointF posicion = personaje->obtenerPosicion();
    posicion.setX(qBound(minX, posicion.x(), maxX));
    posicion.setY(qBound(minY, posicion.y(), maxY));

    personaje->establecerPosicion(posicion);
}

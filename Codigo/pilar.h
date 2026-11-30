#ifndef PILAR_H
#define PILAR_H

#include <QPixmap>
#include <QPointF>
#include <QString>

class QGraphicsPixmapItem;
class QGraphicsColorizeEffect;

enum class Simbolo
{
    Montana,
    Agua,
    Sol
};

class Pilar
{
public:
    Pilar(Simbolo simbolo, QGraphicsPixmapItem *sprite,
          const QPixmap &imagenApagado, const QPixmap &imagenEncendido,
          const QPointF &puntoInteraccion, bool requiereHanaHana);

    void activar();
    void desactivar();

    void iniciarDestello();
    void actualizar(double dt);

    bool estaActivo() const;
    bool requiereHanaHana() const;
    Simbolo obtenerSimbolo() const;
    QPointF obtenerPuntoInteraccion() const;
    double distanciaA(const QPointF &punto) const;

private:
    Simbolo simbolo;
    QGraphicsPixmapItem *sprite;
    QPixmap imagenApagado;
    QPixmap imagenEncendido;
    QPointF puntoInteraccion;
    bool activo;
    bool necesitaHanaHana;
    QGraphicsColorizeEffect *destello;
    double tiempoDestello;
};

#endif

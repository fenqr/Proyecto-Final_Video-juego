#ifndef PLATAFORMA_H
#define PLATAFORMA_H

#include <QPointF>
#include <QRectF>

class QGraphicsPixmapItem;

enum class EjeMovimiento
{
    Horizontal,
    Vertical
};

class Plataforma
{
public:

    Plataforma(QGraphicsPixmapItem *sprite, const QPointF &esquina,
               const QRectF &superficieLocal, EjeMovimiento eje,
               double amplitud, double frecuencia, double fase);

    void actualizar(double dt);
    void reiniciar();

    QRectF obtenerSuperficie() const;
    QRectF obtenerSuperficieAnterior() const;

    QPointF obtenerDesplazamiento() const;

    QRectF obtenerRecorridoSuperficie() const;

    EjeMovimiento obtenerEje() const;
    double obtenerAmplitud() const;

private:
    QPointF calcularDesplazamiento(double t) const;
    void sincronizarSprite();

    QGraphicsPixmapItem *sprite;
    QPointF esquina;
    QRectF superficieLocal;
    EjeMovimiento eje;
    double amplitud;
    double frecuencia;
    double fase;
    double tiempo;
    QPointF desplazamientoActual;
    QPointF desplazamientoAnterior;
};

#endif

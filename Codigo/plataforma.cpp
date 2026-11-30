#include "plataforma.h"

#include <QGraphicsPixmapItem>
#include <QtMath>
#include <cmath>

Plataforma::Plataforma(QGraphicsPixmapItem *sprite, const QPointF &esquina,
                       const QRectF &superficieLocal, EjeMovimiento eje,
                       double amplitud, double frecuencia, double fase)
    : sprite(sprite),
      esquina(esquina),
      superficieLocal(superficieLocal),
      eje(eje),
      amplitud(amplitud),
      frecuencia(frecuencia > 0.0 ? frecuencia : 0.5),
      fase(fase),
      tiempo(0.0)
{
    desplazamientoActual = calcularDesplazamiento(0.0);
    desplazamientoAnterior = desplazamientoActual;
    sincronizarSprite();
}

void Plataforma::actualizar(double dt)
{
    // El tiempo se reinicia cada ciclo (T = 1/f) para que no pierda precisión.
    tiempo = std::fmod(tiempo + dt, 1.0 / frecuencia);

    desplazamientoAnterior = desplazamientoActual;
    desplazamientoActual = calcularDesplazamiento(tiempo);
    sincronizarSprite();
}

QPointF Plataforma::calcularDesplazamiento(double t) const
{
    const double valor = amplitud * qSin(2.0 * M_PI * frecuencia * t + fase);
    return eje == EjeMovimiento::Horizontal ? QPointF(valor, 0.0) : QPointF(0.0, valor);
}

void Plataforma::sincronizarSprite()
{
    if (sprite == nullptr)
        return;

    // La posición lógica conserva decimales; el dibujo usa píxeles enteros.
    // La superficie se mide en píxeles enteros de la imagen, así que Robin
    // (también redondeado) queda exactamente sobre la losa.
    const QPointF posicion = esquina + desplazamientoActual;
    sprite->setPos(qRound(posicion.x()), qRound(posicion.y()));
}

void Plataforma::reiniciar()
{
    tiempo = 0.0;
    desplazamientoActual = calcularDesplazamiento(0.0);
    desplazamientoAnterior = desplazamientoActual;
    sincronizarSprite();
}

QRectF Plataforma::obtenerSuperficie() const
{
    return superficieLocal.translated(esquina + desplazamientoActual);
}

QRectF Plataforma::obtenerSuperficieAnterior() const
{
    return superficieLocal.translated(esquina + desplazamientoAnterior);
}

QPointF Plataforma::obtenerDesplazamiento() const
{
    return desplazamientoActual - desplazamientoAnterior;
}

QRectF Plataforma::obtenerRecorridoSuperficie() const
{
    const QRectF centro = superficieLocal.translated(esquina);
    if (eje == EjeMovimiento::Horizontal)
        return centro.adjusted(-amplitud, 0.0, amplitud, 0.0);
    return centro.adjusted(0.0, -amplitud, 0.0, amplitud);
}

EjeMovimiento Plataforma::obtenerEje() const
{
    return eje;
}

double Plataforma::obtenerAmplitud() const
{
    return amplitud;
}

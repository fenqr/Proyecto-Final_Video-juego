#ifndef PLATAFORMA_H
#define PLATAFORMA_H

#include <QPointF>
#include <QRectF>

class QGraphicsPixmapItem;

// Dirección en la que oscila una plataforma móvil.
enum class EjeMovimiento
{
    Horizontal,
    Vertical
};

// Plataforma móvil del nivel 2 con movimiento armónico simple:
//     desplazamiento(t) = A · sin(2π·f·t + φ)
// La frecuencia f depende de la dificultad (dificultad.h).
// Solo su superficie superior (la losa de piedra) sostiene a Robin; las raíces
// que cuelgan debajo son decorativas. Es una plataforma "de un solo sentido":
// se atraviesa desde abajo y se pisa desde arriba.
class Plataforma
{
public:
    // sprite: imagen ya creada y registrada en el nivel (no se toma su propiedad).
    // esquina: esquina superior izquierda de la imagen en su posición central.
    // superficieLocal: losa de piedra medida dentro de la imagen.
    Plataforma(QGraphicsPixmapItem *sprite, const QPointF &esquina,
               const QRectF &superficieLocal, EjeMovimiento eje,
               double amplitud, double frecuencia, double fase);

    void actualizar(double dt);
    void reiniciar();   // vuelve a t = 0 (reinicio del nivel)

    // Superficie en coordenadas de escena: ahora y antes del último paso.
    QRectF obtenerSuperficie() const;
    QRectF obtenerSuperficieAnterior() const;

    // Cuánto se movió en el último paso (sirve para arrastrar a Robin).
    QPointF obtenerDesplazamiento() const;

    // Zona que recorre la superficie durante todo el ciclo (depuración).
    QRectF obtenerRecorridoSuperficie() const;

    EjeMovimiento obtenerEje() const;
    double obtenerAmplitud() const;

private:
    QPointF calcularDesplazamiento(double t) const;
    void sincronizarSprite();

    QGraphicsPixmapItem *sprite;   // pertenece al nivel
    QPointF esquina;
    QRectF superficieLocal;
    EjeMovimiento eje;
    double amplitud;   // px
    double frecuencia; // Hz
    double fase;       // rad
    double tiempo;     // s
    QPointF desplazamientoActual;
    QPointF desplazamientoAnterior;
};

#endif // PLATAFORMA_H

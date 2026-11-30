#ifndef PILAR_H
#define PILAR_H

#include <QPixmap>
#include <QPointF>
#include <QString>

class QGraphicsPixmapItem;
class QGraphicsColorizeEffect;

// Símbolos de los pilares del nivel 1.
enum class Simbolo
{
    Montana,
    Agua,
    Sol
};

// Pilar interactivo del acertijo. El sprite lo crea el mapa de Tiled; el pilar
// solo cambia su imagen entre el estado apagado y el encendido.
class Pilar
{
public:
    Pilar(Simbolo simbolo, QGraphicsPixmapItem *sprite,
          const QPixmap &imagenApagado, const QPixmap &imagenEncendido,
          const QPointF &puntoInteraccion, bool requiereHanaHana);

    void activar();
    void desactivar();

    // Destello rojo breve (retroalimentación de error) hecho con un efecto de Qt.
    void iniciarDestello();
    void actualizar(double dt);

    bool estaActivo() const;
    bool requiereHanaHana() const;   // fuera del alcance físico de Robin
    Simbolo obtenerSimbolo() const;
    QPointF obtenerPuntoInteraccion() const;
    double distanciaA(const QPointF &punto) const;

private:
    Simbolo simbolo;
    QGraphicsPixmapItem *sprite;   // no es propiedad del pilar: lo libera el nivel
    QPixmap imagenApagado;
    QPixmap imagenEncendido;
    QPointF puntoInteraccion;      // base visible del pilar
    bool activo;
    bool necesitaHanaHana;
    QGraphicsColorizeEffect *destello;   // pertenece al sprite (Qt lo libera con él)
    double tiempoDestello;               // segundos restantes del destello
};

#endif // PILAR_H

#ifndef PERSONAJE_H
#define PERSONAJE_H

#include <QPointF>
#include <QSizeF>
#include <QString>

class QGraphicsPixmapItem;
class QGraphicsScene;

// Clase base abstracta de Robin y Guardian.
// Contiene el estado lógico común (posición, velocidad, vida) y la
// representación gráfica. La posición corresponde al punto de apoyo del
// personaje (centro inferior del sprite: sus pies).
class Personaje
{
public:
    Personaje(int vidaMaxima, double rapidez);
    virtual ~Personaje();

    // Un personaje posee su sprite: copiarlo provocaría doble liberación.
    Personaje(const Personaje &) = delete;
    Personaje &operator=(const Personaje &) = delete;

    // Cada personaje define su propio comportamiento por fotograma.
    virtual void actualizar(double dt) = 0;

    // Movimiento común: posicion += velocidad * dt
    void desplazar(double dt);

    // Combate básico (se usará en bloques posteriores)
    void recibirDanio(int cantidad);
    bool estaVivo() const;

    // Integración con la escena
    void agregarAEscena(QGraphicsScene *escena);
    void retirarDeEscena();

    // Consultas y modificadores
    QPointF obtenerPosicion() const;
    void establecerPosicion(const QPointF &nuevaPosicion);
    QPointF obtenerVelocidad() const;
    double obtenerRapidez() const;
    void establecerRapidez(double nuevaRapidez);
    int obtenerVida() const;
    int obtenerVidaMaxima() const;
    QSizeF obtenerTamanio() const;
    QGraphicsPixmapItem *obtenerSprite() const;

protected:
    // Carga una imagen real de recursos.qrc, la escala a la altura indicada
    // conservando su proporción y la asigna al sprite.
    // Lanza std::runtime_error si la imagen no existe.
    void cargarSprite(const QString &ruta, double alturaDeseada);

    // Copia la posición lógica al ítem gráfico.
    void sincronizarSprite();

    QPointF posicion;
    QPointF velocidad;   // px/s
    double rapidez;      // módulo máximo de la velocidad, px/s
    int vida;
    int vidaMaxima;
    QGraphicsPixmapItem *sprite;   // propiedad de Personaje
};

#endif // PERSONAJE_H

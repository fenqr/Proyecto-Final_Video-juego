#ifndef ROCA_H
#define ROCA_H

#include <QPixmap>
#include <QPointF>
#include <QRectF>
#include <vector>

class QGraphicsPixmapItem;
class QGraphicsScene;

enum class EstadoRoca
{
    Cayendo,
    Rompiendose,
    Terminada
};

struct AnimacionEfecto
{
    std::vector<QPixmap> fotogramas;
    std::vector<QPointF> desplazamientos;
    double segundosPorFotograma = 0.06;
};

class Roca
{
public:

    Roca(QGraphicsScene *escena, const QPixmap &imagen, const AnimacionEfecto *efecto,
         const QPointF &posicionInicial, const QPointF &velocidadInicial);
    ~Roca();

    Roca(const Roca &) = delete;
    Roca &operator=(const Roca &) = delete;

    void aplicarGravedad(double dt);
    void avanzar(double dt);
    void actualizarEfecto(double dt);

    bool rebotarEnSuelo(double ySuelo);
    void rebotarEnPared();

    void romper();
    void terminar();

    QRectF obtenerCaja() const;
    QPointF obtenerPosicion() const;
    QPointF obtenerVelocidad() const;
    void establecerPosicion(const QPointF &nuevaPosicion);
    EstadoRoca obtenerEstado() const;

    bool yaGolpeoARobin() const;
    void marcarGolpeARobin();

    static constexpr double RESTITUCION = 0.55;
    static constexpr double GRAVEDAD = 900.0;

private:
    void sincronizarSprite();

    QGraphicsScene *escena;
    QGraphicsPixmapItem *sprite;
    const AnimacionEfecto *efecto;

    QPointF posicion;
    QPointF velocidad;
    double radio;
    double angulo;
    double velocidadAngular;
    int rebotes;
    EstadoRoca estado;
    bool golpeoARobin;
    int fotogramaEfecto;
    double tiempoEfecto;
};

#endif

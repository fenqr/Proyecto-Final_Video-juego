#ifndef ROCA_H
#define ROCA_H

#include <QPixmap>
#include <QPointF>
#include <QRectF>
#include <vector>

class QGraphicsPixmapItem;
class QGraphicsScene;

// Estado de una roca del derrumbe.
enum class EstadoRoca
{
    Cayendo,      // cae por gravedad y rebota contra el terreno
    Rompiendose,  // muestra el efecto de polvo y piedras
    Terminada     // el nivel la elimina
};

// Fotogramas de un efecto ya escalados, con el punto de apoyo de cada uno.
struct AnimacionEfecto
{
    std::vector<QPixmap> fotogramas;
    std::vector<QPointF> desplazamientos;   // desde el punto de impacto hasta la esquina del fotograma
    double segundosPorFotograma = 0.06;
};

// Roca que cae durante el derrumbe del templo.
// Física: gravedad y rebote inelástico (velocidad tras el choque = -e · velocidad
// antes del choque, con 0 < e < 1). La colisión con el terreno la resuelve el
// nivel, que conoce la cuadrícula; la roca solo integra su movimiento.
class Roca
{
public:
    // La roca crea su propio sprite en la escena y lo libera al destruirse.
    Roca(QGraphicsScene *escena, const QPixmap &imagen, const AnimacionEfecto *efecto,
         const QPointF &posicionInicial, const QPointF &velocidadInicial);
    ~Roca();

    Roca(const Roca &) = delete;
    Roca &operator=(const Roca &) = delete;

    void aplicarGravedad(double dt);
    void avanzar(double dt);              // integra la posición (solo mientras cae)
    void actualizarEfecto(double dt);     // anima el polvo (solo mientras se rompe)

    // Choque con el suelo cuya superficie está en ySuelo: rebote inelástico.
    // Devuelve false si ya no le queda energía para rebotar (debe romperse).
    bool rebotarEnSuelo(double ySuelo);
    void rebotarEnPared();                // invierte la velocidad horizontal

    void romper();                        // empieza el efecto (una sola vez)
    void terminar();                      // desaparece sin efecto (fin del derrumbe)

    QRectF obtenerCaja() const;           // caja de colisión en la escena
    QPointF obtenerPosicion() const;      // centro de la roca
    QPointF obtenerVelocidad() const;
    void establecerPosicion(const QPointF &nuevaPosicion);
    EstadoRoca obtenerEstado() const;

    bool yaGolpeoARobin() const;          // cada roca daña como máximo una vez
    void marcarGolpeARobin();

    static constexpr double RESTITUCION = 0.55;       // e < 1: pierde energía en cada rebote
    static constexpr double GRAVEDAD = 900.0;         // px/s² (la misma que Robin)

private:
    void sincronizarSprite();

    QGraphicsScene *escena;          // no propietario
    QGraphicsPixmapItem *sprite;     // propietario
    const AnimacionEfecto *efecto;        // compartido por todas las rocas (lo guarda el nivel)

    QPointF posicion;                // centro
    QPointF velocidad;
    double radio;
    double angulo;                   // giro visual (no afecta a la física)
    double velocidadAngular;
    int rebotes;
    EstadoRoca estado;
    bool golpeoARobin;
    int fotogramaEfecto;
    double tiempoEfecto;
};

#endif // ROCA_H

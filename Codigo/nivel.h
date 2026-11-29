#ifndef NIVEL_H
#define NIVEL_H

#include <QRectF>
#include <vector>

class QGraphicsScene;
class QGraphicsItem;
class Personaje;

// Estado de las teclas de movimiento que Juego entrega al nivel.
struct EstadoTeclado
{
    bool arriba = false;
    bool abajo = false;
    bool izquierda = false;
    bool derecha = false;
};

// Capas de dibujo (valores de setZValue).
// Los personajes, estructuras, decoración y objetos usarán como Z la
// coordenada y de su base (0 a la altura de la escena), así que quedan
// entre el terreno y la interfaz.
namespace Profundidad
{
constexpr double TERRENO = -1000.0;
constexpr double INTERFAZ = 10000.0;
}

// Clase base abstracta de Nivel1 y Nivel2.
class Nivel
{
public:
    explicit Nivel(QGraphicsScene *escena);
    virtual ~Nivel();

    // Un nivel administra ítems propios: no debe copiarse.
    Nivel(const Nivel &) = delete;
    Nivel &operator=(const Nivel &) = delete;

    virtual void inicializar() = 0;
    virtual void actualizar(double dt, const EstadoTeclado &teclas) = 0;

    QRectF obtenerLimites() const;

protected:
    // Registra un ítem del escenario; el nivel lo liberará al destruirse.
    void agregarElemento(QGraphicsItem *elemento);

    // Mantiene el sprite completo del personaje dentro de los límites.
    void restringirALimites(Personaje *personaje) const;

    QGraphicsScene *escena;                  // no es propiedad del nivel
    QRectF limites;
    std::vector<QGraphicsItem *> elementos;  // propiedad del nivel
};

#endif // NIVEL_H

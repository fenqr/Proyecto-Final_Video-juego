#include "nivel1.h"
#include "robin.h"

#include <QColor>
#include <QGraphicsScene>

namespace
{
constexpr double ANCHO_ESCENA = 960.0;
constexpr double ALTO_ESCENA = 640.0;

// Entrada en la parte inferior del mapa (punto de apoyo = pies de Robin).
constexpr double INICIO_X = ANCHO_ESCENA / 2.0;
constexpr double INICIO_Y = ALTO_ESCENA - 40.0;
}

Nivel1::Nivel1(QGraphicsScene *escena)
    : Nivel(escena),
      robin(nullptr)
{
}

Nivel1::~Nivel1()
{
    // El destructor de Personaje retira el sprite de la escena y lo libera.
    delete robin;
    robin = nullptr;
}

void Nivel1::inicializar()
{
    limites = QRectF(0.0, 0.0, ANCHO_ESCENA, ALTO_ESCENA);
    escena->setSceneRect(limites);
    escena->setBackgroundBrush(QColor(35, 55, 40));

    // Si la imagen no carga, el constructor de Robin lanza una excepción
    // y no queda ningún objeto a medio crear.
    robin = new Robin();
    robin->establecerPosicion(QPointF(INICIO_X, INICIO_Y));
    robin->agregarAEscena(escena);
    restringirALimites(robin);
}

void Nivel1::actualizar(double dt, const EstadoTeclado &teclas)
{
    if (robin == nullptr)
        return;

    // Teclas opuestas presionadas a la vez se anulan.
    const int ejeX = int(teclas.derecha) - int(teclas.izquierda);
    const int ejeY = int(teclas.abajo) - int(teclas.arriba);

    robin->establecerIntencionMovimiento(ejeX, ejeY);
    robin->actualizar(dt);
    restringirALimites(robin);
}

Robin *Nivel1::obtenerRobin() const
{
    return robin;
}

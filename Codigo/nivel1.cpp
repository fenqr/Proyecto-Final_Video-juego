#include "nivel1.h"
#include "robin.h"

#include <QColor>
#include <QGraphicsScene>

namespace
{
// Mapa diseñado en Tiled y registrado en recursos.qrc.
const QString RUTA_MAPA = ":/nivel1_verificado.tmj";

// Nombres de los puntos de aparición en la capa "Puntos de aparicion".
const QString APARICION_ROBIN = "spawn_robin";
}

Nivel1::Nivel1(QGraphicsScene *escena)
    : Nivel(escena),
      robin(nullptr)
{
}

Nivel1::~Nivel1()
{
    // El destructor de Personaje retira el sprite de la escena y lo libera.
    // Los ítems del mapa los libera el destructor de Nivel (vector elementos).
    delete robin;
    robin = nullptr;
}

void Nivel1::inicializar()
{
    escena->setBackgroundBrush(QColor(35, 55, 40));

    // Terreno, estructuras, decoración, objetos interactivos, colisiones y
    // puntos de aparición salen del mapa de Tiled.
    cargarMapaTiled(RUTA_MAPA);

    // Si una imagen de Robin no carga, su constructor lanza una excepción
    // y no queda ningún objeto a medio crear.
    robin = new Robin();
    robin->establecerPosicion(obtenerPuntoAparicion(APARICION_ROBIN));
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

    const QPointF posicionAnterior = robin->obtenerPosicion();

    robin->establecerIntencionMovimiento(ejeX, ejeY);
    robin->actualizar(dt);                          // movimiento y animación
    resolverColisiones(robin, posicionAnterior);    // no atraviesa obstáculos
    restringirALimites(robin);                      // no sale de la escena

    actualizarDepuracion(robin);
}

Robin *Nivel1::obtenerRobin() const
{
    return robin;
}

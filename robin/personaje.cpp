#include "personaje.h"

#include <QGraphicsPixmapItem>
#include <QGraphicsScene>
#include <QPixmap>
#include <stdexcept>

Personaje::Personaje(int vidaMaxima, double rapidez)
    : posicion(0.0, 0.0),
      velocidad(0.0, 0.0),
      rapidez(rapidez),
      vida(vidaMaxima),
      vidaMaxima(vidaMaxima),
      sprite(nullptr)
{
}

Personaje::~Personaje()
{
    // Si el sprite sigue en una escena, se retira primero para que la escena
    // no intente liberarlo de nuevo (evita doble delete).
    retirarDeEscena();
    delete sprite;
    sprite = nullptr;
}

void Personaje::desplazar(double dt)
{
    posicion += velocidad * dt;
}

void Personaje::recibirDanio(int cantidad)
{
    if (cantidad <= 0)
        return;

    vida -= cantidad;
    if (vida < 0)
        vida = 0;
}

bool Personaje::estaVivo() const
{
    return vida > 0;
}

void Personaje::agregarAEscena(QGraphicsScene *escena)
{
    if (sprite == nullptr || escena == nullptr)
        return;

    // Si estaba en otra escena, se retira antes de agregarlo.
    if (sprite->scene() != nullptr && sprite->scene() != escena)
        sprite->scene()->removeItem(sprite);

    if (sprite->scene() == nullptr)
        escena->addItem(sprite);

    sincronizarSprite();
}

void Personaje::retirarDeEscena()
{
    // removeItem() devuelve la responsabilidad de liberar el ítem a Personaje.
    if (sprite != nullptr && sprite->scene() != nullptr)
        sprite->scene()->removeItem(sprite);
}

QPointF Personaje::obtenerPosicion() const
{
    return posicion;
}

void Personaje::establecerPosicion(const QPointF &nuevaPosicion)
{
    posicion = nuevaPosicion;
    sincronizarSprite();
}

QPointF Personaje::obtenerVelocidad() const
{
    return velocidad;
}

double Personaje::obtenerRapidez() const
{
    return rapidez;
}

void Personaje::establecerRapidez(double nuevaRapidez)
{
    if (nuevaRapidez >= 0.0)
        rapidez = nuevaRapidez;
}

int Personaje::obtenerVida() const
{
    return vida;
}

int Personaje::obtenerVidaMaxima() const
{
    return vidaMaxima;
}

QSizeF Personaje::obtenerTamanio() const
{
    if (sprite == nullptr)
        return QSizeF(0.0, 0.0);

    return sprite->boundingRect().size();
}

QGraphicsPixmapItem *Personaje::obtenerSprite() const
{
    return sprite;
}

void Personaje::cargarSprite(const QString &ruta, double alturaDeseada)
{
    QPixmap imagen(ruta);
    if (imagen.isNull())
        throw std::runtime_error("No se pudo cargar el recurso: " + ruta.toStdString());

    // scaledToHeight conserva la proporción original del sprite.
    QPixmap escalada = imagen.scaledToHeight(static_cast<int>(alturaDeseada),
                                             Qt::SmoothTransformation);

    if (sprite == nullptr)
        sprite = new QGraphicsPixmapItem(escalada);
    else
        sprite->setPixmap(escalada);

    // El origen del ítem pasa a ser el centro inferior (pies del personaje).
    sprite->setOffset(-escalada.width() / 2.0, -escalada.height());
    sprite->setTransformationMode(Qt::SmoothTransformation);
    sincronizarSprite();
}

void Personaje::sincronizarSprite()
{
    if (sprite == nullptr)
        return;

    sprite->setPos(posicion);
    // Vista cenital: quien está más abajo se dibuja por delante.
    sprite->setZValue(posicion.y());
}

#include "personaje.h"

#include <QGraphicsPixmapItem>
#include <QGraphicsScene>
#include <QImage>
#include <QTransform>
#include <QtGlobal>
#include <algorithm>
#include <stdexcept>

namespace
{
// Píxeles con alfa menor o igual a este valor se consideran transparentes.
// Evita que restos casi invisibles del borrado de fondos agranden el recorte.
constexpr int UMBRAL_ALFA = 24;

// Caja de colisión de los pies: suficientemente pequeña para pasar por
// aberturas estrechas, suficientemente grande para no atravesar paredes.
constexpr double ANCHO_PIES = 20.0;
constexpr double ALTO_PIES = 10.0;
}

Personaje::Personaje(int vidaMaxima, double rapidez)
    : posicion(0.0, 0.0),
      velocidad(0.0, 0.0),
      rapidez(rapidez),
      vida(vidaMaxima),
      vidaMaxima(vidaMaxima),
      tamanio(0.0, 0.0),
      tamanioPies(ANCHO_PIES, ALTO_PIES),
      sprite(new QGraphicsPixmapItem()),
      animacionActual(nullptr),
      indiceFotograma(0),
      tiempoEnFotograma(0.0),
      reflejado(false)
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
    return tamanio;
}

QGraphicsPixmapItem *Personaje::obtenerSprite() const
{
    return sprite;
}

QRectF Personaje::obtenerCajaPies(const QPointF &posicionPrueba) const
{
    // La posición es el punto de apoyo: la caja queda centrada en x y
    // termina justo en la línea de los pies.
    return QRectF(posicionPrueba.x() - tamanioPies.width() / 2.0,
                  posicionPrueba.y() - tamanioPies.height(),
                  tamanioPies.width(),
                  tamanioPies.height());
}

void Personaje::establecerTamanio(const QSizeF &nuevoTamanio)
{
    tamanio = nuevoTamanio;
}

// ---------------------------------------------------------------------------
// Carga y preparación de animaciones
// ---------------------------------------------------------------------------

std::vector<QString> Personaje::rutasDeFila(const QString &carpeta, int fila,
                                            int primeraColumna, int ultimaColumna)
{
    std::vector<QString> rutas;
    for (int columna = primeraColumna; columna <= ultimaColumna; ++columna)
    {
        rutas.push_back(QString("%1/f%2_c%3.png")
                            .arg(carpeta)
                            .arg(fila, 2, 10, QChar('0'))
                            .arg(columna, 2, 10, QChar('0')));
    }
    return rutas;
}

QRect Personaje::calcularAreaVisible(const QImage &imagen, int umbralAlfa)
{
    int minX = imagen.width();
    int minY = imagen.height();
    int maxX = -1;
    int maxY = -1;

    for (int y = 0; y < imagen.height(); ++y)
    {
        const QRgb *fila = reinterpret_cast<const QRgb *>(imagen.constScanLine(y));
        for (int x = 0; x < imagen.width(); ++x)
        {
            if (qAlpha(fila[x]) > umbralAlfa)
            {
                minX = std::min(minX, x);
                maxX = std::max(maxX, x);
                minY = std::min(minY, y);
                maxY = std::max(maxY, y);
            }
        }
    }

    if (maxX < 0)
        return QRect();   // imagen completamente transparente

    return QRect(QPoint(minX, minY), QPoint(maxX, maxY));
}

void Personaje::leerFotogramas(const std::vector<QString> &rutas,
                               std::vector<QImage> &imagenes, std::vector<QRect> &areas)
{
    if (rutas.empty())
        throw std::runtime_error("Animación sin fotogramas.");

    for (const QString &ruta : rutas)
    {
        QImage imagen(ruta);
        if (imagen.isNull())
            throw std::runtime_error("No se pudo cargar el recurso: " + ruta.toStdString());

        imagen = imagen.convertToFormat(QImage::Format_ARGB32);

        const QRect area = calcularAreaVisible(imagen, UMBRAL_ALFA);
        if (area.isEmpty())
            throw std::runtime_error("El recurso no tiene píxeles visibles: " + ruta.toStdString());

        imagenes.push_back(imagen);
        areas.push_back(area);
    }
}

Animacion Personaje::cargarAnimacion(const std::vector<QString> &rutas,
                                     double alturaVisible,
                                     double segundosPorFotograma,
                                     Qt::TransformationMode modo)
{
    // 1. Leer cada imagen una sola vez y medir su zona visible.
    std::vector<QImage> imagenes;
    std::vector<QRect> areas;
    leerFotogramas(rutas, imagenes, areas);

    QRect zonaComun;          // zona visible común de toda la animación
    int alturaMaxima = 0;
    for (const QRect &area : areas)
    {
        alturaMaxima = std::max(alturaMaxima, area.height());
        zonaComun = zonaComun.united(area);
    }

    // 2. Un único factor para toda la animación: no deforma y conserva
    //    las diferencias reales de postura entre fotogramas.
    const double factor = alturaVisible / alturaMaxima;

    // Eje horizontal de apoyo común: centro de la zona visible de toda la fila.
    // Así el personaje no "tiembla" de lado al cambiar de fotograma.
    const double centroX = zonaComun.left() + zonaComun.width() / 2.0;

    return construirAnimacion(imagenes, areas,
                              std::vector<double>(imagenes.size(), centroX),
                              factor, segundosPorFotograma, modo);
}

Animacion Personaje::cargarAnimacionEscalada(const std::vector<QString> &rutas,
                                             double factor,
                                             double segundosPorFotograma,
                                             Qt::TransformationMode modo,
                                             bool centrarCadaFotograma)
{
    std::vector<QImage> imagenes;
    std::vector<QRect> areas;
    leerFotogramas(rutas, imagenes, areas);

    QRect zonaComun;
    for (const QRect &area : areas)
        zonaComun = zonaComun.united(area);

    std::vector<double> centrosX;
    for (const QRect &area : areas)
    {
        const QRect &referencia = centrarCadaFotograma ? area : zonaComun;
        centrosX.push_back(referencia.left() + referencia.width() / 2.0);
    }

    return construirAnimacion(imagenes, areas, centrosX, factor, segundosPorFotograma, modo);
}

Animacion Personaje::construirAnimacion(const std::vector<QImage> &imagenes,
                                        const std::vector<QRect> &areas,
                                        const std::vector<double> &centrosX,
                                        double factor, double segundosPorFotograma,
                                        Qt::TransformationMode modo)
{
    Animacion animacion;
    animacion.segundosPorFotograma = segundosPorFotograma;
    animacion.modo = modo;

    double mitadAnchoMaxima = 0.0;
    double alturaEscaladaMaxima = 0.0;

    for (std::size_t i = 0; i < imagenes.size(); ++i)
    {
        const QRect &area = areas[i];

        const int ancho = std::max(1, qRound(area.width() * factor));
        const int alto = std::max(1, qRound(area.height() * factor));

        // Recorte en memoria y escalado proporcional.
        const QImage recortada = imagenes[i].copy(area);
        const QImage escalada = recortada.scaled(ancho, alto, Qt::IgnoreAspectRatio, modo);

        // Desplazamiento: el centro de apoyo queda en x = 0 y la base visible
        // (los pies) en y = 0.
        const double desplazamientoX = qRound(-(centrosX[i] - area.left()) * factor);
        const double desplazamientoY = -alto;

        animacion.fotogramas.push_back(QPixmap::fromImage(escalada));
        animacion.desplazamientos.push_back(QPointF(desplazamientoX, desplazamientoY));

        // Extensión máxima a cada lado del punto de apoyo (sirve también
        // cuando el sprite se refleja).
        const double izquierda = -desplazamientoX;
        const double derecha = ancho + desplazamientoX;
        mitadAnchoMaxima = std::max(mitadAnchoMaxima, std::max(izquierda, derecha));
        alturaEscaladaMaxima = std::max(alturaEscaladaMaxima, double(alto));
    }

    animacion.tamanioMaximo = QSizeF(2.0 * mitadAnchoMaxima, alturaEscaladaMaxima);
    return animacion;
}

// ---------------------------------------------------------------------------
// Reproducción de animaciones
// ---------------------------------------------------------------------------

void Personaje::reproducirAnimacion(const Animacion *animacion, bool reflejar)
{
    if (animacion == nullptr || animacion->estaVacia())
        return;

    if (animacion != animacionActual)
    {
        // Transición: la nueva animación empieza desde su primer fotograma.
        animacionActual = animacion;
        indiceFotograma = 0;
        tiempoEnFotograma = 0.0;
        reflejado = reflejar;
        mostrarFotogramaActual();
    }
    else if (reflejar != reflejado)
    {
        // Misma animación en sentido contrario: continúa el ciclo.
        reflejado = reflejar;
        mostrarFotogramaActual();
    }
}

void Personaje::avanzarAnimacion(double dt)
{
    if (animacionActual == nullptr || animacionActual->fotogramas.size() < 2)
        return;

    tiempoEnFotograma += dt;
    bool cambio = false;

    while (tiempoEnFotograma >= animacionActual->segundosPorFotograma)
    {
        tiempoEnFotograma -= animacionActual->segundosPorFotograma;
        indiceFotograma = (indiceFotograma + 1) % int(animacionActual->fotogramas.size());
        cambio = true;
    }

    if (cambio)
        mostrarFotogramaActual();
}

void Personaje::mostrarFotogramaActual()
{
    if (sprite == nullptr || animacionActual == nullptr)
        return;

    sprite->setPixmap(animacionActual->fotogramas[indiceFotograma]);
    sprite->setOffset(animacionActual->desplazamientos[indiceFotograma]);
    sprite->setTransformationMode(animacionActual->modo);

    // El reflejo se hace alrededor del punto de apoyo (origen del ítem).
    sprite->setTransform(QTransform::fromScale(reflejado ? -1.0 : 1.0, 1.0));
}

void Personaje::sincronizarSprite()
{
    if (sprite == nullptr)
        return;

    // La posición lógica conserva decimales; el dibujo se ajusta a píxeles
    // enteros para que el pixel art no se vea borroso.
    sprite->setPos(qRound(posicion.x()), qRound(posicion.y()));

    // Vista cenital: quien está más abajo se dibuja por delante.
    sprite->setZValue(posicion.y());
}

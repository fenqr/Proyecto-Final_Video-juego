#ifndef PERSONAJE_H
#define PERSONAJE_H

#include <QPixmap>
#include <QPointF>
#include <QRect>
#include <QRectF>
#include <QSizeF>
#include <QString>
#include <vector>

class QGraphicsPixmapItem;
class QGraphicsScene;
class QImage;

struct Animacion
{
    std::vector<QPixmap> fotogramas;
    std::vector<QPointF> desplazamientos;
    double segundosPorFotograma = 0.15;
    Qt::TransformationMode modo = Qt::FastTransformation;
    QSizeF tamanioMaximo;

    bool estaVacia() const { return fotogramas.empty(); }
};

class Personaje
{
public:
    Personaje(int vidaMaxima, double rapidez);
    virtual ~Personaje();

    Personaje(const Personaje &) = delete;
    Personaje &operator=(const Personaje &) = delete;

    virtual void actualizar(double dt) = 0;

    void desplazar(double dt);

    void recibirDanio(int cantidad);
    bool estaVivo() const;

    void agregarAEscena(QGraphicsScene *escena);
    void retirarDeEscena();

    QPointF obtenerPosicion() const;
    void establecerPosicion(const QPointF &nuevaPosicion);
    QPointF obtenerVelocidad() const;
    double obtenerRapidez() const;
    void establecerRapidez(double nuevaRapidez);
    int obtenerVida() const;
    int obtenerVidaMaxima() const;
    QSizeF obtenerTamanio() const;
    QGraphicsPixmapItem *obtenerSprite() const;

    QRectF obtenerCajaPies(const QPointF &posicionPrueba) const;

protected:

    static Animacion cargarAnimacion(const std::vector<QString> &rutas,
                                     double alturaVisible,
                                     double segundosPorFotograma,
                                     Qt::TransformationMode modo);

    static Animacion cargarAnimacionEscalada(const std::vector<QString> &rutas,
                                             double factor,
                                             double segundosPorFotograma,
                                             Qt::TransformationMode modo,
                                             bool centrarCadaFotograma);

    static std::vector<QString> rutasDeFila(const QString &carpeta, int fila,
                                            int primeraColumna, int ultimaColumna);

    void reproducirAnimacion(const Animacion *animacion, bool reflejar);

    void avanzarAnimacion(double dt);

    void establecerTamanio(const QSizeF &nuevoTamanio);

    void sincronizarSprite();

    QPointF posicion;
    QPointF velocidad;
    double rapidez;
    int vida;
    int vidaMaxima;
    QSizeF tamanio;
    QSizeF tamanioPies;
    QGraphicsPixmapItem *sprite;

private:
    static QRect calcularAreaVisible(const QImage &imagen, int umbralAlfa);

    static void leerFotogramas(const std::vector<QString> &rutas,
                               std::vector<QImage> &imagenes, std::vector<QRect> &areas);

    static Animacion construirAnimacion(const std::vector<QImage> &imagenes,
                                        const std::vector<QRect> &areas,
                                        const std::vector<double> &centrosX,
                                        double factor, double segundosPorFotograma,
                                        Qt::TransformationMode modo);
    void mostrarFotogramaActual();

    const Animacion *animacionActual;
    int indiceFotograma;
    double tiempoEnFotograma;
    bool reflejado;
};

#endif

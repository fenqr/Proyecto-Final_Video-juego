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

// Secuencia de fotogramas ya procesados y guardados en memoria.
// Cada fotograma tiene su propio desplazamiento para que el punto de apoyo
// (los pies) quede siempre en el origen del sprite.
struct Animacion
{
    std::vector<QPixmap> fotogramas;
    std::vector<QPointF> desplazamientos;
    double segundosPorFotograma = 0.15;
    Qt::TransformationMode modo = Qt::FastTransformation;
    QSizeF tamanioMaximo;   // caja que contiene todos los fotogramas

    bool estaVacia() const { return fotogramas.empty(); }
};

// Clase base abstracta de Robin y Guardian.
// La posición corresponde al punto de apoyo del personaje (centro de sus pies).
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

    // Caja pequeña alrededor de los pies, usada para las colisiones del
    // escenario (no se usa todo el sprite). Recibe una posición de prueba
    // para comprobar un movimiento antes de aceptarlo.
    QRectF obtenerCajaPies(const QPointF &posicionPrueba) const;

protected:
    // Carga una vez las imágenes reales de recursos.qrc y las prepara:
    // recorta el margen transparente, escala todos los fotogramas con el
    // mismo factor (sin deformar) para que el personaje mida alturaVisible
    // y calcula el punto de apoyo de cada uno. No modifica los PNG.
    // Lanza std::runtime_error si un recurso no existe o está vacío.
    static Animacion cargarAnimacion(const std::vector<QString> &rutas,
                                     double alturaVisible,
                                     double segundosPorFotograma,
                                     Qt::TransformationMode modo);

    // Variante con un factor de escala fijo (en lugar de una altura). Sirve
    // para que varias animaciones dibujadas en lienzos distintos conserven
    // la misma proporción del personaje (nivel 2).
    //   centrarCadaFotograma = false: eje común de toda la animación (como
    //     cargarAnimacion); true: cada fotograma se centra en su propia zona
    //     visible (poses en el aire que se desplazan dentro del lienzo).
    static Animacion cargarAnimacionEscalada(const std::vector<QString> &rutas,
                                             double factor,
                                             double segundosPorFotograma,
                                             Qt::TransformationMode modo,
                                             bool centrarCadaFotograma);

    // Rutas de una fila de la hoja original: carpeta/fFF_cCC.png
    static std::vector<QString> rutasDeFila(const QString &carpeta, int fila,
                                            int primeraColumna, int ultimaColumna);

    // Cambia la animación activa. Si es la misma, solo cambia el reflejo
    // y continúa desde el fotograma actual.
    void reproducirAnimacion(const Animacion *animacion, bool reflejar);

    // Avanza la animación activa según el tiempo transcurrido.
    void avanzarAnimacion(double dt);

    void establecerTamanio(const QSizeF &nuevoTamanio);

    // Copia la posición lógica al ítem gráfico.
    void sincronizarSprite();

    QPointF posicion;
    QPointF velocidad;   // px/s
    double rapidez;      // módulo máximo de la velocidad, px/s
    int vida;
    int vidaMaxima;
    QSizeF tamanio;      // tamaño lógico usado para los límites
    QSizeF tamanioPies;  // caja de colisión con el escenario (px)
    QGraphicsPixmapItem *sprite;   // propiedad de Personaje

private:
    static QRect calcularAreaVisible(const QImage &imagen, int umbralAlfa);

    // Lee las imágenes y mide su zona visible (común a las dos funciones de carga).
    static void leerFotogramas(const std::vector<QString> &rutas,
                               std::vector<QImage> &imagenes, std::vector<QRect> &areas);

    // Recorta, escala y ancla cada fotograma (pies en el origen).
    // centrosX: eje horizontal de apoyo de cada fotograma, en píxeles del PNG.
    static Animacion construirAnimacion(const std::vector<QImage> &imagenes,
                                        const std::vector<QRect> &areas,
                                        const std::vector<double> &centrosX,
                                        double factor, double segundosPorFotograma,
                                        Qt::TransformationMode modo);
    void mostrarFotogramaActual();

    const Animacion *animacionActual;   // no es propiedad: pertenece a la clase derivada
    int indiceFotograma;
    double tiempoEnFotograma;
    bool reflejado;
};

#endif // PERSONAJE_H

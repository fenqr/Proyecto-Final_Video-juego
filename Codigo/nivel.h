#ifndef NIVEL_H
#define NIVEL_H

#include <QImage>
#include <QPainterPath>
#include <QPointF>
#include <QRectF>
#include <QSizeF>
#include <QString>
#include <map>
#include <vector>

class QGraphicsScene;
class QGraphicsItem;
class QGraphicsPixmapItem;
class QGraphicsRectItem;
class QJsonObject;
class QPainter;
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
// Personajes y objetos elevados usan como Z la coordenada y de su base
// (entre 0 y la altura de la escena), así que quedan entre SUPERFICIE y PRIMER_PLANO.
namespace Profundidad
{
constexpr double TERRENO = -1000.0;     // capas de tiles
constexpr double SUPERFICIE = -500.0;   // terrazas, escaleras, plataformas pisables
constexpr double PRIMER_PLANO = 9000.0; // vegetación que cuelga sobre todo
constexpr double DEPURACION = 9500.0;   // dibujo de colisiones (F1)
constexpr double INTERFAZ = 10000.0;
}

// Cómo se calcula la profundidad de un sprite estático.
enum class TipoProfundidad
{
    Superficie,   // se pisa: siempre debajo de los personajes
    SegunBase     // elevado: delante o detrás según la y de su base
};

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

    // Muestra u oculta las formas de colisión y la caja de los pies (tecla F1).
    virtual void alternarDepuracion();

    QRectF obtenerLimites() const;

protected:
    // Registra un ítem del escenario; el nivel lo liberará al destruirse.
    void agregarElemento(QGraphicsItem *elemento);

    // ---- Mapa de Tiled (.tmj) --------------------------------------------
    // Lee el mapa exportado por Tiled y construye el escenario:
    //   - capas de tiles      -> un único lienzo en la capa TERRENO
    //   - capas de objetos    -> sprites con la posición y el tamaño de Tiled
    //   - capa "Colisiones"   -> formas (rectángulos, elipses, polígonos, polilíneas)
    //   - capa "Puntos de..." -> puntos de aparición por nombre
    // Las imágenes se buscan en recursos.qrc con la misma ruta relativa del mapa.
    // Lanza std::runtime_error si el archivo o alguna imagen no se puede cargar.
    void cargarMapaTiled(const QString &rutaMapa);

    QPointF obtenerPuntoAparicion(const QString &nombre) const;
    QGraphicsPixmapItem *obtenerObjetoInteractivo(const QString &nombre) const;

    // ---- Colisiones -------------------------------------------------------
    bool hayColision(const QRectF &caja) const;

    // Deja al personaje en la posición más cercana a la deseada sin atravesar
    // obstáculos. Resuelve cada eje por separado para que pueda deslizarse
    // junto a una pared al moverse en diagonal.
    void resolverColisiones(Personaje *personaje, const QPointF &posicionAnterior);

    // Mantiene el sprite completo del personaje dentro de los límites.
    void restringirALimites(Personaje *personaje) const;

    // Actualiza la caja de los pies que se dibuja en modo depuración.
    void actualizarDepuracion(const Personaje *personaje);

    // ---- Sprites sueltos (bloques anteriores; se conserva para Nivel2) ------
    QGraphicsPixmapItem *colocarSpriteEstatico(const QString &ruta,
                                               const QPointF &base,
                                               const QSizeF &tamanioMaximo,
                                               TipoProfundidad tipo);

    QGraphicsScene *escena;                  // no es propiedad del nivel
    QRectF limites;
    std::vector<QGraphicsItem *> elementos;  // propiedad del nivel

private:
    // Lectura de las partes del mapa
    void leerTilesets(const QJsonObject &mapa);
    void dibujarCapaTiles(const QJsonObject &capa, QPainter &pintor,
                          int anchoTile, int altoTile, int columnas);
    void crearObjetosDeCapa(const QJsonObject &capa, int indiceCapa,
                            bool primerPlano, bool interactivos);
    void leerColisiones(const QJsonObject &capa);
    void leerPuntosAparicion(const QJsonObject &capa);
    bool esSuperficieTransitable(const QString &rutaImagen, const QString &tipo) const;

    // Imágenes: cada ruta se lee del disco una sola vez.
    const QImage &obtenerImagen(const QString &ruta);
    const QImage &obtenerImagenRecortada(const QString &ruta);
    static QImage aplicarVolteo(const QImage &imagen, unsigned int gid);
    static QRect calcularAreaVisible(const QImage &imagen);

    std::map<QString, QImage> imagenesCargadas;    // tal como están en el PNG
    std::map<QString, QImage> imagenesRecortadas;  // sin margen transparente

    std::map<int, QString> rutasPorGid;            // gid de Tiled -> ruta qrc
    std::map<QString, QPointF> puntosAparicion;
    std::map<QString, QGraphicsPixmapItem *> objetosInteractivos;  // no propietario

    std::vector<QPainterPath> formasColision;

    // Depuración (los ítems pertenecen al nivel a través de "elementos")
    bool depuracionActiva;
    std::vector<QGraphicsItem *> itemsDepuracion;
    QGraphicsRectItem *cajaPiesDepuracion;
};

#endif // NIVEL_H

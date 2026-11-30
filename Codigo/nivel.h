#ifndef NIVEL_H
#define NIVEL_H

#include <QImage>
#include <QPainterPath>
#include <QPixmap>
#include <QPointF>
#include <QRect>
#include <QRectF>
#include <QSizeF>
#include <QString>
#include <map>
#include <vector>

class QGraphicsScene;
class QGraphicsItem;
class QGraphicsPixmapItem;
class QGraphicsRectItem;
class QGraphicsSimpleTextItem;
class QGraphicsTextItem;
class QJsonObject;
class QPainter;
class Personaje;

struct EstadoTeclado
{
    bool arriba = false;
    bool abajo = false;
    bool izquierda = false;
    bool derecha = false;
    bool saltar = false;
};

enum class Accion
{
    Interactuar,
    Atacar,
    HanaHana
};

struct ObjetoMapa
{
    QGraphicsPixmapItem *sprite = nullptr;
    QString rutaImagen;
    QRectF rectangulo;
    QPointF baseVisible;
    bool volteadoHorizontal = false;
    bool volteadoVertical = false;
};

struct FotogramasNormalizados
{
    std::vector<QPixmap> fotogramas;
    QPointF anclaBase;
    QPointF anclaCentro;
};

namespace Profundidad
{
constexpr double TERRENO = -1000.0;
constexpr double SUPERFICIE = -500.0;
constexpr double PRIMER_PLANO = 9000.0;
constexpr double DEPURACION = 9500.0;
constexpr double INTERFAZ = 10000.0;
}

enum class TipoProfundidad
{
    Superficie,
    SegunBase
};

class Nivel
{
public:
    explicit Nivel(QGraphicsScene *escena);
    virtual ~Nivel();

    Nivel(const Nivel &) = delete;
    Nivel &operator=(const Nivel &) = delete;

    virtual void inicializar() = 0;
    virtual void actualizar(double dt, const EstadoTeclado &teclas) = 0;

    virtual void alternarDepuracion();

    virtual void procesarAccion(Accion accion);

    virtual bool haFinalizado() const;
    virtual int numeroNivel() const;

    QRectF obtenerLimites() const;

    QRectF obtenerAreaCamara() const;

    void mostrarPausa(bool visible);

protected:

    static constexpr double ANCHO_PANTALLA = 960.0;
    static constexpr double ALTO_PANTALLA = 640.0;

    QRectF areaPantalla() const;

    void moverCamara(const QPointF &origen);

    void agregarElemento(QGraphicsItem *elemento);

    void agregarElementoInterfaz(QGraphicsItem *elemento);

    void cargarMapaTiled(const QString &rutaMapa);

    QPointF obtenerPuntoAparicion(const QString &nombre) const;
    const ObjetoMapa *obtenerObjetoInteractivo(const QString &nombre) const;

    QPixmap prepararImagenParaObjeto(const QString &ruta, const ObjetoMapa &objeto,
                                     bool alinearPorContorno = false);

    QRectF eliminarColisionesDentroDe(const QRectF &zona);

    void fijarProfundidadObjeto(int idTiled, double profundidad);

    FotogramasNormalizados normalizarFotogramas(const std::vector<QString> &rutas,
                                                double tamanio, bool igualarCadaFotograma,
                                                int umbralAlfa, int luminanciaMaxima = 256);

    void mostrarAviso(const QString &texto);
    void actualizarAvisos(double dt);

    void actualizarHUD(int vida, int vidaMaxima, double energia, double energiaMaxima);

    void mostrarDialogo(const QString &nombre, const QString &rutaRetrato,
                        const std::vector<QString> &paginas);
    void avanzarDialogo();
    bool dialogoAbierto() const;

    bool hayColision(const QRectF &caja) const;

    void resolverColisiones(Personaje *personaje, const QPointF &posicionAnterior,
                            const std::vector<QRectF> &obstaculosDinamicos = {});

    void restringirALimites(Personaje *personaje) const;

    void actualizarDepuracion(const Personaje *personaje);

    QGraphicsPixmapItem *colocarSpriteEstatico(const QString &ruta,
                                               const QPointF &base,
                                               const QSizeF &tamanioMaximo,
                                               TipoProfundidad tipo);

    QGraphicsScene *escena;
    QRectF limites;
    std::vector<QGraphicsItem *> elementos;

private:

    void leerTilesets(const QJsonObject &mapa);
    void dibujarCapaTiles(const QJsonObject &capa, QPainter &pintor,
                          int anchoTile, int altoTile, int columnas);
    void crearObjetosDeCapa(const QJsonObject &capa, int indiceCapa,
                            bool primerPlano, bool interactivos);
    void leerColisiones(const QJsonObject &capa);
    void leerPuntosAparicion(const QJsonObject &capa);
    bool esSuperficieTransitable(const QString &rutaImagen, const QString &tipo) const;
    static bool leerPropiedadNumerica(const QJsonObject &objeto, const QString &nombre,
                                      double &valor);

    const QImage &obtenerImagen(const QString &ruta);
    const QImage &obtenerImagenRecortada(const QString &ruta);

    int obtenerFilaBaseVisible(const QString &ruta);

    static QImage aplicarVolteo(const QImage &imagen, unsigned int gid);
    static QRect calcularAreaVisible(const QImage &imagen, int umbralAlfa = -1,
                                     int luminanciaMaxima = 256);

    std::map<QString, QImage> imagenesCargadas;
    std::map<QString, QImage> imagenesRecortadas;
    std::map<QString, QRect> areasVisibles;

    std::map<int, QString> rutasPorGid;
    std::map<QString, QPointF> puntosAparicion;
    std::map<QString, ObjetoMapa> objetosInteractivos;
    std::map<int, QGraphicsPixmapItem *> spritesPorId;

    std::vector<QPainterPath> formasColision;
    std::vector<QGraphicsItem *> dibujosColision;

    bool depuracionActiva;
    std::vector<QGraphicsItem *> itemsDepuracion;
    QGraphicsRectItem *cajaPiesDepuracion;

    QPointF origenCamara;
    std::vector<QGraphicsItem *> itemsInterfaz;

    QGraphicsRectItem *veloPausa;
    QGraphicsSimpleTextItem *textoPausa;

    QGraphicsSimpleTextItem *textoAviso;
    QGraphicsRectItem *fondoAviso;
    double tiempoAviso;

    void crearHUD();
    QGraphicsRectItem *barraVida;
    QGraphicsRectItem *barraEnergia;
    QGraphicsSimpleTextItem *textoVida;
    QGraphicsSimpleTextItem *textoEnergia;

    void crearCuadroDialogo();
    void mostrarPaginaActual();

    QGraphicsRectItem *fondoDialogo;
    QGraphicsPixmapItem *retratoDialogo;
    QGraphicsSimpleTextItem *nombreDialogo;
    QGraphicsTextItem *textoDialogo;
    QGraphicsSimpleTextItem *indicadorDialogo;
    std::vector<QString> paginasDialogo;
    std::size_t paginaActual;
    QString rutaRetratoActual;
};

#endif

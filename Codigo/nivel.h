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

// Estado de las teclas de movimiento que Juego entrega al nivel.
struct EstadoTeclado
{
    bool arriba = false;
    bool abajo = false;
    bool izquierda = false;
    bool derecha = false;
    bool saltar = false;   // barra espaciadora (solo la usa el nivel 2)
};

// Acciones puntuales del jugador (una por pulsación).
enum class Accion
{
    Interactuar,   // E: leer, activar, continuar diálogo
    Atacar,        // J: ataque básico
    HanaHana       // K: poder Hana Hana no Mi
};

// Datos de un objeto con nombre leído de la capa "Objetos interactivos".
struct ObjetoMapa
{
    QGraphicsPixmapItem *sprite = nullptr;   // pertenece al nivel (vector elementos)
    QString rutaImagen;                      // imagen asignada en Tiled
    QRectF rectangulo;                       // posición y tamaño en la escena
    QPointF baseVisible;                     // centro de la base visible (donde toca el suelo)
    bool volteadoHorizontal = false;
    bool volteadoVertical = false;
};

// Fotogramas de un objeto o efecto colocados sobre un lienzo común, para que
// al animarse no cambien de tamaño ni de posición.
struct FotogramasNormalizados
{
    std::vector<QPixmap> fotogramas;   // todos del mismo tamaño
    QPointF anclaBase;                 // centro de la base visible, en coordenadas del lienzo
    QPointF anclaCentro;               // centro de la zona visible, en coordenadas del lienzo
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

    // Acción puntual del jugador (E o K). Cada nivel decide qué hacer.
    virtual void procesarAccion(Accion accion);

    // true cuando el nivel terminó (tras su escena final). Juego lo consulta
    // y emite la señal nivelFinalizado(numeroNivel()).
    virtual bool haFinalizado() const;
    virtual int numeroNivel() const;

    QRectF obtenerLimites() const;

    // Zona de la escena que debe mostrar la vista (cámara). En el nivel 1
    // coincide con todo el mapa; en el nivel 2 sigue a Robin.
    QRectF obtenerAreaCamara() const;

    // Pausa (Escape): Juego deja de actualizar el nivel y este muestra un
    // velo con el texto "Pausa". La interfaz de menús puede sustituirlo.
    void mostrarPausa(bool visible);

protected:
    // Tamaño de la pantalla de juego en píxeles de escena.
    static constexpr double ANCHO_PANTALLA = 960.0;
    static constexpr double ALTO_PANTALLA = 640.0;

    // Rectángulo de la pantalla en coordenadas de pantalla (origen 0,0).
    // El HUD, los avisos y el diálogo se colocan con estas medidas.
    QRectF areaPantalla() const;

    // Mueve la cámara: su esquina superior izquierda pasa a "origen" (escena)
    // y la interfaz (HUD, avisos, diálogo) se desplaza con ella.
    void moverCamara(const QPointF &origen);

    // Registra un ítem del escenario; el nivel lo liberará al destruirse.
    void agregarElemento(QGraphicsItem *elemento);

    // Igual que agregarElemento, pero para la interfaz: el ítem se coloca en
    // coordenadas de pantalla y acompaña a la cámara.
    void agregarElementoInterfaz(QGraphicsItem *elemento);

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
    const ObjetoMapa *obtenerObjetoInteractivo(const QString &nombre) const;

    // Prepara otra imagen (por ejemplo, otro fotograma) para que ocupe exactamente
    // el mismo lugar que un objeto del mapa: mismo tamaño y mismo volteo.
    // alinearPorContorno = true: la base del dibujo nuevo se hace coincidir con
    // la del original usando su contorno oscuro (útil cuando el objeto está
    // dibujado en otra altura dentro de su PNG, como los pilares encendidos).
    QPixmap prepararImagenParaObjeto(const QString &ruta, const ObjetoMapa &objeto,
                                     bool alinearPorContorno = false);

    // Elimina las colisiones cuyo contorno queda dentro de la zona indicada
    // (por ejemplo, la de una puerta). Devuelve el rectángulo que ocupaban
    // (vacío si no había ninguna).
    QRectF eliminarColisionesDentroDe(const QRectF &zona);

    // Fija la profundidad de un objeto del mapa por su id de Tiled. Sirve para
    // corregir desde el código solapamientos de perspectiva sin editar el mapa.
    void fijarProfundidadObjeto(int idTiled, double profundidad);

    // Normaliza una animación por sus límites alfa:
    //   igualarCadaFotograma = true : cada fotograma se escala para que su
    //     núcleo opaco (alfa > umbral) mida "tamanio" de ancho; los núcleos se
    //     alinean por el centro de su base (objetos cuyo dibujo cambia de
    //     tamaño o de posición entre fotogramas, como el vestigio).
    //   igualarCadaFotograma = false: un único factor para todos (la zona
    //     visible común mide "tamanio" de alto) y se conserva la posición
    //     relativa de cada fotograma (efectos dibujados sobre lienzos iguales).
    //   luminanciaMaxima: si es menor que 256, el núcleo solo considera píxeles
    //     oscuros (el contorno del dibujo). Sirve cuando un brillo casi opaco
    //     rodea al objeto y no debe contarse como parte de él.
    FotogramasNormalizados normalizarFotogramas(const std::vector<QString> &rutas,
                                                double tamanio, bool igualarCadaFotograma,
                                                int umbralAlfa, int luminanciaMaxima = 256);

    // ---- Avisos breves (no detienen el juego) ------------------------------
    void mostrarAviso(const QString &texto);
    void actualizarAvisos(double dt);

    // ---- HUD (esquina superior izquierda) -----------------------------------
    void actualizarHUD(int vida, int vidaMaxima, double energia, double energiaMaxima);

    // ---- Cuadro de diálogo (parte inferior de la pantalla) ------------------
    // Cada página se muestra hasta que el jugador pulsa E.
    void mostrarDialogo(const QString &nombre, const QString &rutaRetrato,
                        const std::vector<QString> &paginas);
    void avanzarDialogo();
    bool dialogoAbierto() const;

    // ---- Colisiones -------------------------------------------------------
    bool hayColision(const QRectF &caja) const;

    // Deja al personaje en la posición más cercana a la deseada sin atravesar
    // obstáculos. Resuelve cada eje por separado para que pueda deslizarse
    // junto a una pared al moverse en diagonal.
    // obstaculosDinamicos: cajas de pies de otros personajes (por ejemplo, el
    // guardián). Si ya se solapaban, solo se permite el movimiento que no
    // aumenta el solape, para que nunca queden atrapados entre sí.
    void resolverColisiones(Personaje *personaje, const QPointF &posicionAnterior,
                            const std::vector<QRectF> &obstaculosDinamicos = {});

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
    static bool leerPropiedadNumerica(const QJsonObject &objeto, const QString &nombre,
                                      double &valor);

    // Imágenes: cada ruta se lee del disco una sola vez.
    const QImage &obtenerImagen(const QString &ruta);
    const QImage &obtenerImagenRecortada(const QString &ruta);
    // Fila de la imagen donde termina la parte visible (sus "pies"), contada
    // desde arriba. Se calcula una vez por ruta.
    int obtenerFilaBaseVisible(const QString &ruta);

    static QImage aplicarVolteo(const QImage &imagen, unsigned int gid);
    static QRect calcularAreaVisible(const QImage &imagen, int umbralAlfa = -1,
                                     int luminanciaMaxima = 256);

    std::map<QString, QImage> imagenesCargadas;    // tal como están en el PNG
    std::map<QString, QImage> imagenesRecortadas;  // sin margen transparente
    std::map<QString, QRect> areasVisibles;        // zona no transparente de cada PNG

    std::map<int, QString> rutasPorGid;            // gid de Tiled -> ruta qrc
    std::map<QString, QPointF> puntosAparicion;
    std::map<QString, ObjetoMapa> objetosInteractivos;
    std::map<int, QGraphicsPixmapItem *> spritesPorId;   // id de Tiled -> sprite (no propietario)

    std::vector<QPainterPath> formasColision;
    std::vector<QGraphicsItem *> dibujosColision;   // paralelo a formasColision (depuración)

    // Depuración (los ítems pertenecen al nivel a través de "elementos")
    bool depuracionActiva;
    std::vector<QGraphicsItem *> itemsDepuracion;
    QGraphicsRectItem *cajaPiesDepuracion;

    // Cámara: esquina superior izquierda visible e ítems que la acompañan
    QPointF origenCamara;
    std::vector<QGraphicsItem *> itemsInterfaz;   // no propietario (están en "elementos")

    // Pausa
    QGraphicsRectItem *veloPausa;
    QGraphicsSimpleTextItem *textoPausa;

    // Aviso breve
    QGraphicsSimpleTextItem *textoAviso;
    QGraphicsRectItem *fondoAviso;
    double tiempoAviso;

    // HUD (los ítems pertenecen al nivel a través de "elementos")
    void crearHUD();
    QGraphicsRectItem *barraVida;
    QGraphicsRectItem *barraEnergia;
    QGraphicsSimpleTextItem *textoVida;
    QGraphicsSimpleTextItem *textoEnergia;

    // Cuadro de diálogo (los ítems pertenecen al nivel a través de "elementos")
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

#endif // NIVEL_H

#ifndef NIVEL2_H
#define NIVEL2_H

#include "nivel.h"
#include "dificultad.h"
#include "guardian.h"
#include "puzzle.h"
#include "roca.h"

#include <QPointF>
#include <QRectF>
#include <QString>
#include <array>
#include <map>
#include <vector>

class QGraphicsEllipseItem;
class QGraphicsPixmapItem;
class QGraphicsRectItem;
class QGraphicsSimpleTextItem;
class QJsonObject;
class Plataforma;
class Robin;

class Nivel2 : public Nivel
{
public:

    Nivel2(QGraphicsScene *escena, Dificultad dificultad,
           const HistorialGuardian &historialGuardian = HistorialGuardian());
    ~Nivel2() override;

    void inicializar() override;
    void actualizar(double dt, const EstadoTeclado &teclas) override;
    void procesarAccion(Accion accion) override;
    void alternarDepuracion() override;
    bool haFinalizado() const override;
    int numeroNivel() const override;

private:

    struct Tileset
    {
        int primerGid = 0;
        QString nombre;
        int cantidadEnTsx = 0;
        std::map<int, QString> rutas;
    };

    enum class EstadoDerrumbe
    {
        Inactivo,
        Activo,
        Superado
    };

    void cargarMapa();
    void leerTilesets(const QJsonObject &mapa);
    void leerTilesetExterno(Tileset &tileset, const QString &rutaTsx);
    QString rutaDeGid(int gid) const;
    void crearFondo(const QJsonObject &capa);
    void crearBloques(const QJsonObject &capa);
    void crearObjetosGraficos(const QJsonObject &capa, double profundidadBase,
                              bool interactivos);
    QGraphicsPixmapItem *crearSpriteObjeto(const QJsonObject &objeto, double profundidad);
    void crearPlataformas(const QJsonObject &capa);
    void leerPuntos(const QJsonObject &capa, bool rocas);
    void leerActivadores(const QJsonObject &capa);
    void leerColisionesExtra(const QJsonObject &capa);
    void cargarEfectos();

    void crearGuardian();
    void reiniciarNivel(const QString &motivo);

    void pasoFisico(double paso, int ejeX);
    void moverHorizontal(QPointF &pies, double dx) const;
    void separarDelGuardian(QPointF &pies) const;
    QRectF cajaCuerpo(const QPointF &pies) const;
    bool haySolido(const QRectF &caja) const;
    bool celdaSolida(int columna, int fila) const;
    double sueloDebajo(double x, double y) const;

    void comprobarActivadores();
    void iniciarDerrumbe();
    void terminarDerrumbe();
    void actualizarDerrumbe(double dt);
    void generarOleada();
    void crearRoca(const QPointF &origen);
    void actualizarRocas(double paso);
    void eliminarRocas();
    void actualizarTemporizador();

    void atacar();
    void usarHanaHana();
    void actualizarGuardian(double dt);
    void actualizarAtaqueHana(double dt);
    void actualizarBarraGuardian();

    void interactuar();
    bool cercaDelAltar() const;
    void abrirAcertijo();
    void cerrarAcertijo();
    void crearInterfazAcertijo();
    void moverCursorAcertijo(int paso);
    void confirmarAcertijo();
    void actualizarInterfazAcertijo(double dt);
    void mostrarVestigio();
    void actualizarVestigio(double dt);
    void recogerVestigio();
    void actualizarFinal(double dt);
    void hablarRobin(const std::vector<QString> &paginas);

    void actualizarCamara(double dt, bool inmediata);
    void crearDepuracion();
    void actualizarDepuracionNivel();

    Dificultad dificultad;
    ParametrosDificultad parametros;
    HistorialGuardian historialInicial;

    Robin *robin;
    Guardian *guardian;
    std::vector<Plataforma *> plataformas;
    std::vector<Roca *> rocas;

    int columnas;
    int filas;
    int anchoTile;
    int altoTile;
    std::vector<bool> solidos;
    std::vector<QRectF> colisionesExtra;
    std::vector<Tileset> tilesets;
    std::map<QString, QPointF> puntosAparicion;
    std::vector<QPointF> puntosRocas;
    QRectF activadorInicio;
    QRectF activadorFin;
    QPointF puntoInicio;
    QPointF puntoGuardian;
    double arenaMinima;
    double arenaMaxima;

    QRectF rectanguloAltar;
    QGraphicsPixmapItem *spriteVestigio;
    QGraphicsEllipseItem *haloVestigio;
    QRectF rectanguloVestigio;
    double tiempoBrillo;

    double acumuladorFisica;
    bool saltoPresionado;
    double bufferSalto;
    Plataforma *soporte;
    double camaraX;

    EstadoDerrumbe derrumbe;
    double tiempoRestante;
    double tiempoSiguienteRoca;

    struct RocaPendiente
    {
        double retraso;
        QPointF origen;
    };
    std::vector<RocaPendiente> rocasPendientes;
    QGraphicsSimpleTextItem *textoDificultad;
    double tiempoTemblor;
    std::vector<QPixmap> imagenesRoca;
    AnimacionEfecto efectoRoca;
    QGraphicsRectItem *fondoTemporizador;
    QGraphicsSimpleTextItem *textoTemporizador;

    bool arenaAnunciada;
    bool guardianDerrotado;
    AnimacionEfecto animacionHana;
    QGraphicsPixmapItem *efectoHana;
    bool hanaActiva;
    int fotogramaHana;
    double tiempoHana;
    bool danioHanaAplicado;
    QPointF puntoImpactoHana;
    QGraphicsRectItem *fondoBarraGuardian;
    QGraphicsRectItem *barraGuardian;

    Puzzle puzzle;
    bool acertijoAbierto;
    bool eligiendoSimbolo;
    int cursorAcertijo;
    int piezaElegida;
    double tiempoCierreAcertijo;
    double tiempoDestello;
    int piezaConError;
    int simboloConError;
    bool izquierdaAnterior;
    bool derechaAnterior;
    std::vector<QGraphicsItem *> itemsAcertijo;
    std::array<QGraphicsRectItem *, 3> marcosPiezas;
    std::array<QGraphicsSimpleTextItem *, 3> etiquetasPiezas;
    std::array<QGraphicsRectItem *, 3> marcosSimbolos;
    QGraphicsSimpleTextItem *textoRespuesta;
    QGraphicsSimpleTextItem *textoInstrucciones;

    bool vestigioVisible;
    bool vestigioRecogido;
    bool finalPendiente;
    bool fundiendo;
    bool finalizado;
    double tiempoFundido;
    QGraphicsRectItem *fundido;

    int intento;

    bool depuracion;
    std::vector<QGraphicsItem *> itemsDepuracion;
    std::vector<QGraphicsRectItem *> superficiesDepuracion;
    QGraphicsRectItem *cuerpoDepuracion;
};

#endif

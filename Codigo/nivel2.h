#ifndef NIVEL2_H
#define NIVEL2_H

#include "nivel.h"
#include "dificultad.h"
#include "guardian.h"   // HistorialGuardian
#include "puzzle.h"
#include "roca.h"       // AnimacionEfecto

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

// Nivel 2: templo subterráneo con vista lateral.
//   1. Recorrido con saltos y plataformas móviles (MAS).
//   2. Derrumbe: temporizador, rocas con rebote inelástico y temblor de cámara.
//   3. Combate final contra el guardián (conserva lo aprendido en el nivel 1).
//   4. Acertijo arqueológico en el altar y recogida del vestigio.
// Sin checkpoints: al caer, perder la vida o agotar el tiempo se reinicia
// todo el nivel 2 (nunca se vuelve al nivel 1).
class Nivel2 : public Nivel
{
public:
    // historialGuardian: lo que el guardián aprendió en el nivel 1. Es el
    // estado inicial de su memoria en cada intento del nivel 2.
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
    // Una entrada de la tabla de tilesets del mapa.
    struct Tileset
    {
        int primerGid = 0;
        QString nombre;                    // nombre del .tsx, sin extensión
        int cantidadEnTsx = 0;             // tiles que trae el .tsx
        std::map<int, QString> rutas;      // id local -> ruta qrc
    };

    // Estados del derrumbe (no se repite en el mismo intento).
    enum class EstadoDerrumbe
    {
        Inactivo,
        Activo,
        Superado
    };

    // ---- Carga del mapa (nivel2.tmj) ---------------------------------------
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

    // ---- Intento del nivel ---------------------------------------------------
    void crearGuardian();
    void reiniciarNivel(const QString &motivo);

    // ---- Física de Robin ---------------------------------------------------
    void pasoFisico(double paso, int ejeX);
    void moverHorizontal(QPointF &pies, double dx) const;
    void separarDelGuardian(QPointF &pies) const;
    QRectF cajaCuerpo(const QPointF &pies) const;
    bool haySolido(const QRectF &caja) const;
    bool celdaSolida(int columna, int fila) const;
    double sueloDebajo(double x, double y) const;   // primera superficie a partir de y

    // ---- Derrumbe y rocas ----------------------------------------------------
    void comprobarActivadores();
    void iniciarDerrumbe();
    void terminarDerrumbe();
    void actualizarDerrumbe(double dt);
    void generarOleada();
    void crearRoca(const QPointF &origen);
    void actualizarRocas(double paso);
    void eliminarRocas();
    void actualizarTemporizador();

    // ---- Combate -------------------------------------------------------------
    void atacar();
    void usarHanaHana();
    void actualizarGuardian(double dt);
    void actualizarAtaqueHana(double dt);
    void actualizarBarraGuardian();

    // ---- Altar, acertijo y vestigio ------------------------------------------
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

    // ---- Cámara y depuración -----------------------------------------------
    void actualizarCamara(double dt, bool inmediata);
    void crearDepuracion();
    void actualizarDepuracionNivel();

    Dificultad dificultad;
    ParametrosDificultad parametros;       // tabla central (dificultad.h)
    HistorialGuardian historialInicial;    // memoria heredada del nivel 1

    Robin *robin;                          // propiedad del nivel
    Guardian *guardian;                    // propiedad del nivel
    std::vector<Plataforma *> plataformas; // propiedad del nivel
    std::vector<Roca *> rocas;             // propiedad del nivel

    // Mapa
    int columnas;
    int filas;
    int anchoTile;
    int altoTile;
    std::vector<bool> solidos;             // filas * columnas
    std::vector<QRectF> colisionesExtra;   // capa "Colisiones" (hoy vacía)
    std::vector<Tileset> tilesets;
    std::map<QString, QPointF> puntosAparicion;
    std::vector<QPointF> puntosRocas;
    QRectF activadorInicio;
    QRectF activadorFin;
    QPointF puntoInicio;
    QPointF puntoGuardian;
    double arenaMinima;
    double arenaMaxima;

    // Objetos interactivos
    QRectF rectanguloAltar;
    QGraphicsPixmapItem *spriteVestigio;   // pertenece a "elementos"
    QGraphicsEllipseItem *haloVestigio;    // pertenece a "elementos"
    QRectF rectanguloVestigio;
    double tiempoBrillo;

    // Física
    double acumuladorFisica;
    bool saltoPresionado;
    double bufferSalto;
    Plataforma *soporte;
    double camaraX;

    // Derrumbe
    EstadoDerrumbe derrumbe;
    double tiempoRestante;
    double tiempoSiguienteRoca;           // s hasta la próxima oleada

    // Rocas de la oleada que aún no han aparecido (caen escalonadas).
    struct RocaPendiente
    {
        double retraso;   // s que faltan para que aparezca
        QPointF origen;
    };
    std::vector<RocaPendiente> rocasPendientes;
    QGraphicsSimpleTextItem *textoDificultad;   // HUD: dificultad actual
    double tiempoTemblor;
    std::vector<QPixmap> imagenesRoca;
    AnimacionEfecto efectoRoca;
    QGraphicsRectItem *fondoTemporizador;
    QGraphicsSimpleTextItem *textoTemporizador;

    // Combate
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

    // Acertijo
    Puzzle puzzle;
    bool acertijoAbierto;
    bool eligiendoSimbolo;                 // false: elige pieza; true: elige símbolo
    int cursorAcertijo;
    int piezaElegida;
    double tiempoCierreAcertijo;           // > 0: se cierra solo tras completarlo
    double tiempoDestello;                 // marca roja de un error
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

    // Final
    bool vestigioVisible;
    bool vestigioRecogido;
    bool finalPendiente;
    bool fundiendo;
    bool finalizado;
    double tiempoFundido;
    QGraphicsRectItem *fundido;

    // Reinicio
    int intento;

    // Depuración (F1)
    bool depuracion;
    std::vector<QGraphicsItem *> itemsDepuracion;
    std::vector<QGraphicsRectItem *> superficiesDepuracion;
    QGraphicsRectItem *cuerpoDepuracion;
};

#endif // NIVEL2_H

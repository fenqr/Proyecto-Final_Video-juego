#include "nivel2.h"
#include "plataforma.h"
#include "robin.h"

#include <QBrush>
#include <QColor>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFont>
#include <QGraphicsEllipseItem>
#include <QGraphicsPixmapItem>
#include <QGraphicsRectItem>
#include <QGraphicsScene>
#include <QGraphicsSimpleTextItem>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPainter>
#include <QPen>
#include <QPixmap>
#include <QRadialGradient>
#include <QRandomGenerator>
#include <QTransform>
#include <QXmlStreamReader>
#include <QtMath>
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace
{
const QString RUTA_MAPA = ":/nivel2.tmj";

// Banderas de volteo que Tiled guarda en los bits altos de cada gid.
constexpr unsigned int VOLTEO_HORIZONTAL = 0x80000000u;
constexpr unsigned int VOLTEO_VERTICAL = 0x40000000u;
constexpr unsigned int MASCARA_GID = 0x1FFFFFFFu;

// ---------------------------------------------------------------------------
// Tilesets sin imágenes en su .tsx (plataformas, Decoracion, santuario).
// Tiled numera las imágenes de una colección en el orden en que se añadieron,
// que es el alfabético de la carpeta. La correspondencia se verificó con las
// dimensiones de los objetos del mapa: 11 de los 13 objetos de decoración
// coinciden exactamente en tamaño o proporción con su PNG (los otros dos están
// estirados en Tiled), y las tres plataformas y las tres piezas del santuario
// coinciden exactamente. El vestigio (id 3 de santuario) lo indicó el equipo.
// ---------------------------------------------------------------------------
const char *const IMAGENES_PLATAFORMAS[] = {
    "borde_derecho", "borde_izquierdo", "escalera_baja", "escalera_sube", "hoja",
    "movil_cuerda", "movil_musgo_1", "movil_musgo_2", "movil_musgo_3",
    "saliente_derecho", "saliente_izquierdo", "soporte_piedra", "suelo_largo", "suelo_musgo"};

const char *const IMAGENES_DECORACION[] = {
    "antorcha_pared", "antorcha_pedestal", "arco", "arco_esquina", "arco_fragmento",
    "columna_1", "columna_2", "columna_3", "columna_alta", "columna_enredadera",
    "columna_rota", "columnas_dobles", "enredadera_1", "enredadera_2", "enredadera_larga",
    "escalera_madera", "escombros_1", "escombros_musgo", "estatua", "estela",
    "farol_ruina", "piedra_planta", "raices", "ruina_escalonada", "vegetacion_raices"};

const char *const IMAGENES_SANTUARIO[] = {
    ":/recursos/nivel2/escenario/santuario/altar.png",
    ":/recursos/nivel2/escenario/santuario/estandarte.png",
    ":/recursos/nivel2/escenario/santuario/idolo.png",
    ":/recursos/nivel2/acertijo/vestigio/f01_c01.png"};

// Movimiento de cada plataforma: A · sin(2π·f·t + fase). La frecuencia viene
// de la dificultad; amplitudes 32 px (horizontal) y 48 px (vertical).
struct ConfiguracionPlataforma
{
    const char *nombre;
    EjeMovimiento eje;
    double amplitud;   // px
    double fase;       // rad
};
const ConfiguracionPlataforma CONFIGURACION_PLATAFORMAS[] = {
    {"plataforma_1", EjeMovimiento::Horizontal, 32.0, 0.0},
    {"plataforma_2", EjeMovimiento::Vertical, 48.0, M_PI / 2.0},
    {"plataforma_3", EjeMovimiento::Horizontal, 32.0, M_PI},
};

// Superficie pisable de una plataforma móvil: la losa de piedra superior.
constexpr int UMBRAL_ALFA_LOSA = 128;
constexpr double FRACCION_FILA_LOSA = 0.5;
constexpr int FILAS_HASTA_ANCHO_LOSA = 10;
constexpr double GROSOR_LOSA = 10.0;

// Física con paso fijo: el resultado no depende de los FPS.
constexpr double PASO_FISICO = 1.0 / 120.0;  // s
constexpr int MAXIMO_PASOS = 12;
constexpr double BUFFER_SALTO = 0.12;         // s
constexpr double TOLERANCIA_PLATAFORMA = 2.0; // px
constexpr double EPSILON = 1e-6;

// Caja del cuerpo de Robin (pies en la base) y del guardián.
constexpr double ANCHO_CUERPO = 22.0;
constexpr double ALTO_CUERPO = 50.0;
constexpr double ANCHO_GUARDIAN = 40.0;
constexpr double ALTO_GUARDIAN = 90.0;

// Profundidad (Z) de las capas del nivel 2, de atrás hacia delante:
//   fondo -1100 < decoración trasera -1050 < bloques -1000 < objetos
//   interactivos -900 < plataformas móviles -500 < decoración frontal -300
//   < Robin y guardián (Z = y de sus pies, entre 0 y 640) < rocas 8000
//   < efectos de combate 8500-8601 < depuración 9500 < HUD y diálogos 10000.
// La decoración frontal queda delante del terreno pero detrás de los
// personajes y de las rocas, para que nunca oculte los obstáculos.
// (El nivel 1 no usa estos valores.)
constexpr double PROFUNDIDAD_DECORACION_FRONTAL = -300.0;
// Tope para CUALQUIER objeto gráfico del mapa (decoración trasera, frontal y
// objetos interactivos), sea cual sea su imagen, id o tileset: siempre queda
// por debajo de los personajes (Z >= 0) y de las rocas (8000).
constexpr double PROFUNDIDAD_MAXIMA_DECORACION = -200.0;

// Cámara
constexpr double SUAVIZADO_CAMARA = 8.0;      // 1/s
constexpr double TEMBLOR_HORIZONTAL = 3.0;    // px (solo visual)
constexpr double TEMBLOR_VERTICAL = 2.0;      // px

// Derrumbe
// fin_derrumbe está en Tiled antes del último precipicio (x ≈ 2367). Se lleva
// al comienzo del último suelo para que haya que completar todo el recorrido.
constexpr double X_FIN_DERRUMBE = 2496.0;
constexpr double PRIMERA_OLEADA = 0.6;        // s tras empezar el derrumbe
// Límite de seguridad (rocas en escena + pendientes). Con oleadas de hasta 4
// rocas cada 0,8 s y unos 2 s de vida por roca hay unas 10 a la vez: 30 no
// recorta ninguna oleada y evita la acumulación si algo fallara.
constexpr int MAXIMO_ROCAS = 30;
// Preferencia de puntos: por delante de Robin y dentro de la pantalla.
// Nunca justo encima de ella (a menos de 90 px): así siempre puede verlas
// venir y el recorrido se puede completar sin daño en difícil (comprobado
// con una simulación de las mismas físicas y oleadas sobre el mapa real).
constexpr double DISTANCIA_MINIMA_ROBIN = 90.0; // px en horizontal
constexpr double DELANTE_MAXIMO = 480.0;      // px por delante
constexpr double MARGEN_PANTALLA = 24.0;      // px: no se generan rocas fuera de la vista
constexpr double ESCALONAMIENTO_OLEADA = 0.25;// s entre rocas de una misma oleada
constexpr double ESCALONAMIENTO_AZAR = 0.08;  // s extra al azar
constexpr double DESVIO_PUNTO = 18.0;         // px al azar alrededor de cada punto
constexpr double TAMANIO_ROCA = 38.0;         // px (lado mayor)
constexpr double ANCHO_EFECTO_ROCA = 100.0;   // px
constexpr double BASE_EFECTO_ROCA = 345.0;    // fila del suelo del polvo en el PNG (469 px de alto)
constexpr double VELOCIDAD_LATERAL_ROCA = 50.0;
constexpr double SEGUNDOS_AVISO_TIEMPO = 5.0; // el temporizador se pone rojo

// Combate (reglas del nivel 1 en coordenadas laterales)
constexpr double ALCANCE_ATAQUE = 55.0 + ANCHO_GUARDIAN / 2.0;   // del centro de Robin al del guardián
constexpr int DANIO_ATAQUE = 10;
constexpr double ALCANCE_ATAQUE_HANA = 150.0;
constexpr int DANIO_ATAQUE_HANA = 25;
constexpr double RADIO_IMPACTO_HANA = 40.0;
constexpr double COSTE_HANA_HANA = 35.0;
constexpr double SEGUNDOS_FOTOGRAMA_HANA = 0.10;
constexpr int FOTOGRAMA_IMPACTO_HANA = 3;     // las manos golpean (c04)
constexpr double ALTO_EFECTO_HANA = 110.0;
constexpr double ALTURA_VERTICAL_COMBATE = 70.0;   // diferencia de altura máxima para golpear
constexpr double MARGEN_GOLPE_GUARDIAN = 12.0;

// Altar y vestigio
constexpr double MARGEN_ALTAR = 30.0;         // px a cada lado del altar
constexpr double FRECUENCIA_BRILLO = 0.8;     // Hz del resplandor
constexpr double DURACION_FUNDIDO = 1.5;      // s

// Acertijo: pieza i -> símbolo correcto. Verificado sobre los dibujos:
//   f01_c01 vasija de barro      -> Agua (recipiente del agua)
//   f01_c02 piedra de moler      -> Montaña (la piedra de la tierra)
//   f01_c03 colgante de oro con rayos -> Sol
const std::array<Simbolo, 3> RESPUESTAS_ACERTIJO = {Simbolo::Agua, Simbolo::Montana, Simbolo::Sol};
// Los símbolos se muestran en otro orden (ninguno debajo de su pieza).
const std::array<Simbolo, 3> ORDEN_SIMBOLOS = {Simbolo::Montana, Simbolo::Sol, Simbolo::Agua};
const QString CARPETA_PIEZAS = ":/recursos/nivel2/acertijo/objetos";

// Retratos del cuadro de diálogo (los mismos del nivel 1)
const QString NOMBRE_ROBIN = "Robin";
const QString RETRATO_PENSATIVA = ":/recursos/interfaz/retratos/f01_c05.png";

QString nombreSimbolo(Simbolo simbolo)
{
    switch (simbolo)
    {
    case Simbolo::Montana: return "Montaña";
    case Simbolo::Agua:    return "Agua";
    case Simbolo::Sol:     return "Sol";
    }
    return "?";
}

std::runtime_error errorMapa(const QString &mensaje)
{
    return std::runtime_error(mensaje.toStdString());
}

QImage cargarImagen(const QString &ruta)
{
    QImage imagen(ruta);
    if (imagen.isNull())
        throw errorMapa("No se pudo cargar el recurso: " + ruta
                        + "\n¿Está registrado en recursos.qrc?");
    return imagen.convertToFormat(QImage::Format_ARGB32);
}

QImage voltearSegunGid(const QImage &imagen, unsigned int gidCompleto)
{
    const double sx = (gidCompleto & VOLTEO_HORIZONTAL) ? -1.0 : 1.0;
    const double sy = (gidCompleto & VOLTEO_VERTICAL) ? -1.0 : 1.0;
    if (sx > 0.0 && sy > 0.0)
        return imagen;
    return imagen.transformed(QTransform::fromScale(sx, sy));
}

// Zona con alfa mayor que el umbral (recorta márgenes transparentes).
QRect areaOpaca(const QImage &imagen, int umbral)
{
    int izquierda = imagen.width(), derecha = -1, arriba = imagen.height(), abajo = -1;
    for (int y = 0; y < imagen.height(); ++y)
    {
        const QRgb *fila = reinterpret_cast<const QRgb *>(imagen.constScanLine(y));
        for (int x = 0; x < imagen.width(); ++x)
        {
            if (qAlpha(fila[x]) > umbral)
            {
                izquierda = std::min(izquierda, x);
                derecha = std::max(derecha, x);
                arriba = std::min(arriba, y);
                abajo = std::max(abajo, y);
            }
        }
    }
    if (derecha < izquierda)
        return imagen.rect();
    return QRect(QPoint(izquierda, arriba), QPoint(derecha, abajo));
}

// Imagen recortada a su zona visible y escalada para que su lado mayor mida "lado".
QPixmap cargarRecortada(const QString &ruta, double lado)
{
    const QImage imagen = cargarImagen(ruta);
    const QImage recorte = imagen.copy(areaOpaca(imagen, 24));
    const double factor = lado / std::max(recorte.width(), recorte.height());
    return QPixmap::fromImage(recorte.scaled(std::max(1, qRound(recorte.width() * factor)),
                                             std::max(1, qRound(recorte.height() * factor)),
                                             Qt::IgnoreAspectRatio, Qt::SmoothTransformation));
}

// Mide la losa de piedra superior de una plataforma móvil.
QRectF medirLosa(const QImage &imagen)
{
    const int ancho = imagen.width();
    const int alto = imagen.height();

    int filaSuperior = -1;
    for (int y = 0; y < alto && filaSuperior < 0; ++y)
    {
        const QRgb *fila = reinterpret_cast<const QRgb *>(imagen.constScanLine(y));
        int opacos = 0;
        for (int x = 0; x < ancho; ++x)
            opacos += qAlpha(fila[x]) > UMBRAL_ALFA_LOSA ? 1 : 0;
        if (opacos >= ancho * FRACCION_FILA_LOSA)
            filaSuperior = y;
    }
    if (filaSuperior < 0)
        return QRectF(0.0, 0.0, ancho, GROSOR_LOSA);

    const int y = std::min(alto - 1, filaSuperior + FILAS_HASTA_ANCHO_LOSA);
    const QRgb *fila = reinterpret_cast<const QRgb *>(imagen.constScanLine(y));
    int izquierda = ancho;
    int derecha = -1;
    for (int x = 0; x < ancho; ++x)
    {
        if (qAlpha(fila[x]) > UMBRAL_ALFA_LOSA)
        {
            izquierda = std::min(izquierda, x);
            derecha = std::max(derecha, x);
        }
    }
    if (derecha < izquierda)
        return QRectF(0.0, filaSuperior, ancho, GROSOR_LOSA);

    return QRectF(izquierda, filaSuperior, derecha - izquierda + 1, GROSOR_LOSA);
}

// Cambia el texto manteniendo el centro horizontal (el ítem ya está en la escena).
void cambiarTextoCentrado(QGraphicsSimpleTextItem *texto, const QString &nuevo)
{
    const double anchoAnterior = texto->boundingRect().width();
    texto->setText(nuevo);
    texto->moveBy((anchoAnterior - texto->boundingRect().width()) / 2.0, 0.0);
}
}

// ===========================================================================
// Construcción
// ===========================================================================

Nivel2::Nivel2(QGraphicsScene *escena, Dificultad dificultad,
               const HistorialGuardian &historialGuardian)
    : Nivel(escena),
      dificultad(dificultad),
      parametros(parametrosDificultad(dificultad)),
      historialInicial(historialGuardian),
      robin(nullptr),
      guardian(nullptr),
      columnas(0),
      filas(0),
      anchoTile(32),
      altoTile(32),
      arenaMinima(0.0),
      arenaMaxima(0.0),
      spriteVestigio(nullptr),
      haloVestigio(nullptr),
      tiempoBrillo(0.0),
      acumuladorFisica(0.0),
      saltoPresionado(false),
      bufferSalto(0.0),
      soporte(nullptr),
      camaraX(0.0),
      derrumbe(EstadoDerrumbe::Inactivo),
      tiempoRestante(0.0),
      tiempoSiguienteRoca(0.0),
      textoDificultad(nullptr),
      tiempoTemblor(0.0),
      fondoTemporizador(nullptr),
      textoTemporizador(nullptr),
      arenaAnunciada(false),
      guardianDerrotado(false),
      efectoHana(nullptr),
      hanaActiva(false),
      fotogramaHana(0),
      tiempoHana(0.0),
      danioHanaAplicado(false),
      fondoBarraGuardian(nullptr),
      barraGuardian(nullptr),
      puzzle({Simbolo::Montana, Simbolo::Agua, Simbolo::Sol}),
      acertijoAbierto(false),
      eligiendoSimbolo(false),
      cursorAcertijo(0),
      piezaElegida(-1),
      tiempoCierreAcertijo(0.0),
      tiempoDestello(0.0),
      piezaConError(-1),
      simboloConError(-1),
      izquierdaAnterior(false),
      derechaAnterior(false),
      marcosPiezas{nullptr, nullptr, nullptr},
      etiquetasPiezas{nullptr, nullptr, nullptr},
      marcosSimbolos{nullptr, nullptr, nullptr},
      textoRespuesta(nullptr),
      textoInstrucciones(nullptr),
      vestigioVisible(false),
      vestigioRecogido(false),
      finalPendiente(false),
      fundiendo(false),
      finalizado(false),
      tiempoFundido(0.0),
      fundido(nullptr),
      intento(1),
      depuracion(false),
      cuerpoDepuracion(nullptr)
{
    puzzle.configurarAsociaciones(RESPUESTAS_ACERTIJO);
}

Nivel2::~Nivel2()
{
    // Robin y el guardián retiran su sprite en el destructor de Personaje;
    // cada roca retira el suyo. Los demás ítems pertenecen a Nivel.
    delete robin;
    robin = nullptr;
    delete guardian;
    guardian = nullptr;

    eliminarRocas();
    for (Plataforma *plataforma : plataformas)
        delete plataforma;
    plataformas.clear();
}

void Nivel2::inicializar()
{
    cargarMapa();
    cargarEfectos();

    robin = new Robin();
    robin->activarModoLateral();
    robin->establecerPosicion(puntoInicio);
    robin->agregarAEscena(escena);

    crearGuardian();

    // Fundido final (interfaz: cubre la pantalla aunque la cámara se mueva).
    fundido = new QGraphicsRectItem(areaPantalla());
    fundido->setBrush(Qt::black);
    fundido->setPen(Qt::NoPen);
    fundido->setOpacity(0.0);
    fundido->setVisible(false);
    fundido->setZValue(Profundidad::INTERFAZ + 100);
    agregarElementoInterfaz(fundido);

    tiempoRestante = parametros.tiempoEscape;
    actualizarCamara(0.0, true);
    actualizarHUD(robin->obtenerVida(), robin->obtenerVidaMaxima(),
                  robin->obtenerEnergia(), robin->obtenerEnergiaMaxima());

    // Dificultad actual, bajo las barras de vida y energía.
    textoDificultad = new QGraphicsSimpleTextItem(
        QString("Dificultad: %1").arg(QString::fromUtf8(etiquetaDificultad(dificultad))));
    QFont fuente;
    fuente.setPointSize(9);
    fuente.setBold(true);
    textoDificultad->setFont(fuente);
    textoDificultad->setBrush(QColor(250, 225, 150));
    textoDificultad->setPos(areaPantalla().left() + 14.0, areaPantalla().top() + 56.0);
    textoDificultad->setZValue(Profundidad::INTERFAZ + 1);
    agregarElementoInterfaz(textoDificultad);

    mostrarAviso(QString("Nivel 2: el templo subterráneo (%1)")
                     .arg(QString::fromUtf8(etiquetaDificultad(dificultad))));
}

void Nivel2::crearGuardian()
{
    // El mismo agente del nivel 1, fortalecido y con su memoria intacta.
    guardian = new Guardian(Guardian::configuracionFinal(dificultad), dificultad);
    guardian->establecerHistorial(historialInicial);
    guardian->activarModoLateral(arenaMinima, arenaMaxima);
    guardian->establecerPuntoInicial(puntoGuardian);
    guardian->agregarAEscena(escena);
}

bool Nivel2::haFinalizado() const
{
    return finalizado;
}

int Nivel2::numeroNivel() const
{
    return 2;
}

// ===========================================================================
// Ciclo del nivel
// ===========================================================================

void Nivel2::actualizar(double dt, const EstadoTeclado &teclas)
{
    if (robin == nullptr || finalizado)
        return;

    const int ejeX = (teclas.derecha ? 1 : 0) - (teclas.izquierda ? 1 : 0);
    const bool pulsoIzquierda = teclas.izquierda && !izquierdaAnterior;
    const bool pulsoDerecha = teclas.derecha && !derechaAnterior;
    izquierdaAnterior = teclas.izquierda;
    derechaAnterior = teclas.derecha;

    // El salto responde a la pulsación; si llega un instante antes de tocar
    // el suelo, se recuerda brevemente.
    if (teclas.saltar && !saltoPresionado)
        bufferSalto = BUFFER_SALTO;
    saltoPresionado = teclas.saltar;

    // Final: diálogo y fundido a negro.
    if (finalPendiente || fundiendo)
    {
        actualizarFinal(dt);
        actualizarAvisos(dt);
        return;
    }

    // Con un diálogo abierto el nivel queda en pausa (también el temporizador).
    if (dialogoAbierto())
    {
        bufferSalto = 0.0;
        actualizarAvisos(dt);
        return;
    }

    // Con el acertijo abierto la acción también se detiene.
    if (acertijoAbierto)
    {
        if (pulsoIzquierda)
            moverCursorAcertijo(-1);
        if (pulsoDerecha)
            moverCursorAcertijo(1);
        actualizarInterfazAcertijo(dt);
        actualizarVestigio(dt);
        actualizarAvisos(dt);
        return;
    }

    // Paso fijo: se simulan tantos pasos de 1/120 s como tiempo haya pasado.
    acumuladorFisica += dt;
    int pasos = 0;
    while (acumuladorFisica >= PASO_FISICO && pasos < MAXIMO_PASOS)
    {
        pasoFisico(PASO_FISICO, ejeX);
        acumuladorFisica -= PASO_FISICO;
        ++pasos;
    }
    if (pasos == MAXIMO_PASOS)
        acumuladorFisica = 0.0;

    robin->actualizar(dt);   // temporizadores y animación
    actualizarGuardian(dt);
    actualizarAtaqueHana(dt);
    comprobarActivadores();
    actualizarDerrumbe(dt);
    actualizarVestigio(dt);

    // Sin checkpoints: cualquier derrota reinicia el nivel 2 completo.
    if (robin->obtenerPosicion().y() - ALTO_CUERPO > limites.bottom())
    {
        reiniciarNivel("Robin cayó al vacío");
        return;
    }
    if (!robin->estaVivo() && robin->animacionDerrotaTerminada())
    {
        reiniciarNivel("Robin fue derrotada");
        return;
    }
    if (derrumbe == EstadoDerrumbe::Activo && tiempoRestante <= 0.0)
    {
        reiniciarNivel("El templo se derrumbó");
        return;
    }

    actualizarCamara(dt, false);
    actualizarAvisos(dt);
    actualizarHUD(robin->obtenerVida(), robin->obtenerVidaMaxima(),
                  robin->obtenerEnergia(), robin->obtenerEnergiaMaxima());
    actualizarTemporizador();
    actualizarBarraGuardian();
    actualizarDepuracionNivel();
}

void Nivel2::procesarAccion(Accion accion)
{
    if (robin == nullptr || finalizado || fundiendo)
        return;

    // E avanza el diálogo abierto.
    if (dialogoAbierto())
    {
        if (accion == Accion::Interactuar)
            avanzarDialogo();
        return;
    }
    if (finalPendiente)
        return;

    // Acertijo: E confirma, J sale.
    if (acertijoAbierto)
    {
        if (accion == Accion::Interactuar)
            confirmarAcertijo();
        else if (accion == Accion::Atacar && tiempoCierreAcertijo <= 0.0)
            cerrarAcertijo();
        return;
    }

    if (!robin->estaVivo())
        return;

    switch (accion)
    {
    case Accion::Interactuar:
        interactuar();
        break;
    case Accion::Atacar:
        atacar();
        break;
    case Accion::HanaHana:
        usarHanaHana();
        break;
    }
}

void Nivel2::reiniciarNivel(const QString &motivo)
{
    // Derrumbe y rocas
    eliminarRocas();
    derrumbe = EstadoDerrumbe::Inactivo;
    tiempoRestante = parametros.tiempoEscape;
    tiempoTemblor = 0.0;

    // Plataformas en su fase inicial
    for (Plataforma *plataforma : plataformas)
        plataforma->reiniciar();

    // Guardián nuevo con la memoria heredada del nivel 1 (no la del intento fallido)
    delete guardian;
    guardian = nullptr;
    crearGuardian();
    guardianDerrotado = false;
    arenaAnunciada = false;
    hanaActiva = false;
    if (efectoHana != nullptr)
        efectoHana->setVisible(false);

    // Acertijo y vestigio
    puzzle.reiniciar();
    cerrarAcertijo();
    tiempoCierreAcertijo = 0.0;
    for (QGraphicsSimpleTextItem *etiqueta : etiquetasPiezas)
        if (etiqueta != nullptr)
            cambiarTextoCentrado(etiqueta, "?");
    vestigioVisible = false;
    vestigioRecogido = false;
    if (spriteVestigio != nullptr)
        spriteVestigio->setVisible(false);
    if (haloVestigio != nullptr)
        haloVestigio->setVisible(false);

    // Robin: posición, vida y energía iniciales
    robin->reaparecer(puntoInicio);
    soporte = nullptr;
    bufferSalto = 0.0;
    acumuladorFisica = 0.0;

    ++intento;
    actualizarCamara(0.0, true);
    actualizarTemporizador();
    actualizarBarraGuardian();
    mostrarAviso(QString("%1. Intento %2").arg(motivo).arg(intento));
}

// ===========================================================================
// Física de Robin (paso fijo)
// ===========================================================================

void Nivel2::pasoFisico(double paso, int ejeX)
{
    // 1. Plataformas móviles.
    for (Plataforma *plataforma : plataformas)
        plataforma->actualizar(paso);

    QPointF pies = robin->obtenerPosicion();

    // 2. Si Robin estaba sobre una plataforma, la acompaña.
    if (soporte != nullptr)
    {
        const QPointF arrastre = soporte->obtenerDesplazamiento();
        moverHorizontal(pies, arrastre.x());
        pies.ry() += arrastre.y();
    }

    // 3. Controles y gravedad.
    robin->establecerIntencionLateral(ejeX);
    if (bufferSalto > 0.0 && robin->saltar())
    {
        bufferSalto = 0.0;
        soporte = nullptr;
    }
    bufferSalto = std::max(0.0, bufferSalto - paso);
    robin->aplicarGravedad(paso);

    const QPointF velocidad = robin->obtenerVelocidad();

    // 4. Eje horizontal (paredes, bordes del mapa y cuerpo del guardián).
    moverHorizontal(pies, velocidad.x() * paso);
    separarDelGuardian(pies);

    // 5. Eje vertical.
    const double piesAntes = pies.y();
    pies.ry() += velocidad.y() * paso;

    bool apoyado = false;
    Plataforma *nuevoSoporte = nullptr;

    if (velocidad.y() >= 0.0)
    {
        if (haySolido(cajaCuerpo(pies)))
        {
            const int fila = int(std::floor((pies.y() - EPSILON) / altoTile));
            pies.setY(fila * altoTile);
            apoyado = true;
        }
        else
        {
            // Losa de una plataforma: solo si los pies venían desde arriba.
            const QRectF caja = cajaCuerpo(pies);
            for (Plataforma *plataforma : plataformas)
            {
                const QRectF superficie = plataforma->obtenerSuperficie();
                const QRectF anterior = plataforma->obtenerSuperficieAnterior();
                const bool solapaX = caja.right() > superficie.left() && caja.left() < superficie.right();
                const bool veniaDesdeArriba =
                    piesAntes <= std::max(superficie.top(), anterior.top()) + TOLERANCIA_PLATAFORMA;

                if (solapaX && veniaDesdeArriba && pies.y() >= superficie.top())
                {
                    pies.setY(superficie.top());
                    apoyado = true;
                    nuevoSoporte = plataforma;
                    break;
                }
            }
        }
    }
    else if (haySolido(cajaCuerpo(pies)))
    {
        const int fila = int(std::floor(cajaCuerpo(pies).top() / altoTile));
        pies.setY((fila + 1) * altoTile + ALTO_CUERPO);
        robin->golpearTecho();
    }

    soporte = nuevoSoporte;
    if (apoyado)
        robin->aterrizar();
    else
        robin->dejarSuelo();

    robin->establecerPosicion(pies);

    // 6. Rocas (misma cuadrícula y mismo paso fijo).
    actualizarRocas(paso);
}

void Nivel2::moverHorizontal(QPointF &pies, double dx) const
{
    if (qFuzzyIsNull(dx))
        return;

    const double mitad = ANCHO_CUERPO / 2.0;
    pies.rx() += dx;
    pies.setX(qBound(limites.left() + mitad, pies.x(), limites.right() - mitad));

    const QRectF caja = cajaCuerpo(pies);
    if (!haySolido(caja))
        return;

    if (dx > 0.0)
    {
        const int columna = int(std::floor((caja.right() - EPSILON) / anchoTile));
        pies.setX(columna * anchoTile - mitad);
    }
    else
    {
        const int columna = int(std::floor(caja.left() / anchoTile));
        pies.setX((columna + 1) * anchoTile + mitad);
    }
}

void Nivel2::separarDelGuardian(QPointF &pies) const
{
    // El guardián vivo es sólido: Robin no lo atraviesa (puede saltarlo).
    if (guardian == nullptr || guardianDerrotado)
        return;

    const QPointF base = guardian->obtenerPosicion();
    const QRectF cuerpoGuardian(base.x() - ANCHO_GUARDIAN / 2.0, base.y() - ALTO_GUARDIAN,
                                ANCHO_GUARDIAN, ALTO_GUARDIAN);
    if (!cajaCuerpo(pies).intersects(cuerpoGuardian))
        return;

    const double mitad = ANCHO_CUERPO / 2.0;
    QPointF corregido = pies;
    corregido.setX(pies.x() < base.x() ? cuerpoGuardian.left() - mitad
                                       : cuerpoGuardian.right() + mitad);
    corregido.setX(qBound(limites.left() + mitad, corregido.x(), limites.right() - mitad));
    if (!haySolido(cajaCuerpo(corregido)))
        pies = corregido;
}

QRectF Nivel2::cajaCuerpo(const QPointF &pies) const
{
    return QRectF(pies.x() - ANCHO_CUERPO / 2.0, pies.y() - ALTO_CUERPO,
                  ANCHO_CUERPO, ALTO_CUERPO);
}

bool Nivel2::celdaSolida(int columna, int fila) const
{
    if (columna < 0 || columna >= columnas || fila < 0 || fila >= filas)
        return false;   // fuera del mapa: aire (debajo está el vacío)
    return solidos[std::size_t(fila * columnas + columna)];
}

bool Nivel2::haySolido(const QRectF &caja) const
{
    // Intervalos semiabiertos: tocar el borde de una celda no es chocar.
    const int columnaInicial = int(std::floor(caja.left() / anchoTile));
    const int columnaFinal = int(std::floor((caja.right() - EPSILON) / anchoTile));
    const int filaInicial = int(std::floor(caja.top() / altoTile));
    const int filaFinal = int(std::floor((caja.bottom() - EPSILON) / altoTile));

    for (int fila = filaInicial; fila <= filaFinal; ++fila)
        for (int columna = columnaInicial; columna <= columnaFinal; ++columna)
            if (celdaSolida(columna, fila))
                return true;

    for (const QRectF &extra : colisionesExtra)
        if (caja.intersects(extra))
            return true;
    return false;
}

double Nivel2::sueloDebajo(double x, double y) const
{
    // Primera fila sólida en esa columna a partir de la altura y.
    const int columna = int(std::floor(x / anchoTile));
    for (int fila = std::max(0, int(std::floor(y / altoTile))); fila < filas; ++fila)
        if (celdaSolida(columna, fila))
            return fila * altoTile;
    return limites.bottom();
}

// ===========================================================================
// Cámara
// ===========================================================================

void Nivel2::actualizarCamara(double dt, bool inmediata)
{
    if (robin == nullptr)
        return;

    const double anchoVista = areaPantalla().width();
    const double objetivo = qBound(limites.left(),
                                   robin->obtenerPosicion().x() - anchoVista / 2.0,
                                   std::max(limites.left(), limites.right() - anchoVista));

    if (inmediata)
        camaraX = objetivo;
    else
        camaraX += (objetivo - camaraX) * (1.0 - std::exp(-SUAVIZADO_CAMARA * dt));

    // Temblor del derrumbe: solo mueve la vista, nunca las coordenadas físicas.
    QPointF temblor(0.0, 0.0);
    if (derrumbe == EstadoDerrumbe::Activo)
    {
        temblor = QPointF(TEMBLOR_HORIZONTAL * qSin(tiempoTemblor * 43.0),
                          TEMBLOR_VERTICAL * qSin(tiempoTemblor * 57.0));
    }

    moverCamara(QPointF(qRound(camaraX + temblor.x()), qRound(limites.top() + temblor.y())));
}

// ===========================================================================
// Carga del mapa
// ===========================================================================

void Nivel2::cargarMapa()
{
    QFile archivo(RUTA_MAPA);
    if (!archivo.open(QIODevice::ReadOnly))
        throw errorMapa("No se pudo abrir el mapa: " + RUTA_MAPA);

    QJsonParseError errorLectura;
    const QJsonDocument documento = QJsonDocument::fromJson(archivo.readAll(), &errorLectura);
    if (documento.isNull() || !documento.isObject())
        throw errorMapa("El mapa no es un JSON válido (" + RUTA_MAPA + "): "
                        + errorLectura.errorString());

    const QJsonObject mapa = documento.object();
    columnas = mapa["width"].toInt();
    filas = mapa["height"].toInt();
    anchoTile = mapa["tilewidth"].toInt();
    altoTile = mapa["tileheight"].toInt();
    if (columnas <= 0 || filas <= 0 || anchoTile <= 0 || altoTile <= 0)
        throw errorMapa("El mapa no indica un tamaño válido: " + RUTA_MAPA);

    // 100 x 20 tiles de 32 px = 3200 x 640 px.
    limites = QRectF(0.0, 0.0, columnas * anchoTile, filas * altoTile);
    escena->setSceneRect(limites);
    solidos.assign(std::size_t(columnas * filas), false);

    leerTilesets(mapa);

    // Las capas se recorren en el orden de Tiled; cada tipo tiene su capa de
    // dibujo (Z): fondo < decoración trasera < bloques < objetos interactivos
    // < plataformas móviles < decoración frontal < personajes < rocas y efectos
    // < interfaz (ver PROFUNDIDAD_DECORACION_FRONTAL).
    for (const QJsonValue &valor : mapa["layers"].toArray())
    {
        const QJsonObject capa = valor.toObject();
        if (!capa["visible"].toBool(true))
            continue;

        const QString tipo = capa["type"].toString();
        const QString nombre = capa["name"].toString().trimmed();

        if (tipo == "imagelayer")
            crearFondo(capa);
        else if (tipo == "tilelayer")
            crearBloques(capa);
        else if (tipo != "objectgroup")
            continue;
        else if (nombre.startsWith("Decoración trasera", Qt::CaseInsensitive))
            crearObjetosGraficos(capa, Profundidad::TERRENO - 50.0, false);
        else if (nombre.startsWith("Decoración frontal", Qt::CaseInsensitive))
            crearObjetosGraficos(capa, PROFUNDIDAD_DECORACION_FRONTAL, false);
        else if (nombre.startsWith("Objetos interactivos", Qt::CaseInsensitive))
            crearObjetosGraficos(capa, Profundidad::TERRENO + 100.0, true);
        else if (nombre.startsWith("Plataformas m", Qt::CaseInsensitive))
            crearPlataformas(capa);
        else if (nombre.startsWith("Rocas", Qt::CaseInsensitive))
            leerPuntos(capa, true);
        else if (nombre.startsWith("Colisiones", Qt::CaseInsensitive))
            leerColisionesExtra(capa);
        else if (nombre.startsWith("Activadores", Qt::CaseInsensitive))
            leerActivadores(capa);
        else if (nombre.startsWith("Puntos", Qt::CaseInsensitive))
            leerPuntos(capa, false);
    }

    // Puntos de aparición apoyados sobre el terreno (en Tiled están unos
    // píxeles por encima del suelo).
    auto buscar = [this](const QString &nombre, const QPointF &porDefecto) {
        auto encontrado = puntosAparicion.find(nombre);
        return encontrado != puntosAparicion.end() ? encontrado->second : porDefecto;
    };
    QPointF inicio = buscar("spawn_robin", QPointF(2.5 * anchoTile, 0.0));
    inicio.setX(std::max(inicio.x(), ANCHO_CUERPO / 2.0 + 1.0));
    puntoInicio = QPointF(inicio.x(), sueloDebajo(inicio.x(), inicio.y()));

    const QPointF guardianTiled = buscar("spawn_guardian", QPointF(limites.right() - 400.0, 0.0));
    puntoGuardian = QPointF(guardianTiled.x(), sueloDebajo(guardianTiled.x(), guardianTiled.y()));

    // Arena del guardián: el último suelo (desde fin_derrumbe hasta el borde).
    arenaMinima = X_FIN_DERRUMBE + ANCHO_GUARDIAN / 2.0 + 4.0;
    arenaMaxima = limites.right() - ANCHO_GUARDIAN / 2.0 - 4.0;

    if (activadorInicio.isNull())
        throw errorMapa("Falta el activador inicio_derrumbe en " + RUTA_MAPA);
    if (activadorFin.isNull())
        throw errorMapa("Falta el activador fin_derrumbe en " + RUTA_MAPA);
    if (puntosRocas.empty())
        throw errorMapa("La capa Rocas no tiene puntos de generación en " + RUTA_MAPA);
    if (rectanguloAltar.isNull() || spriteVestigio == nullptr)
        throw errorMapa("Faltan altar_acertijo o vestigio_final en " + RUTA_MAPA);
}

void Nivel2::leerTilesets(const QJsonObject &mapa)
{
    for (const QJsonValue &valor : mapa["tilesets"].toArray())
    {
        const QJsonObject datos = valor.toObject();
        Tileset tileset;
        tileset.primerGid = datos["firstgid"].toInt();

        if (!datos.contains("source"))
        {
            // Tileset incrustado en el mapa.
            tileset.nombre = datos["name"].toString();
            for (const QJsonValue &valorTile : datos["tiles"].toArray())
            {
                const QJsonObject tile = valorTile.toObject();
                tileset.rutas[tile["id"].toInt()] = ":/" + QDir::cleanPath(tile["image"].toString());
            }
            tileset.cantidadEnTsx = int(tileset.rutas.size());
            tilesets.push_back(tileset);
            continue;
        }

        const QString fuente = datos["source"].toString();
        tileset.nombre = QFileInfo(fuente).completeBaseName();

        // Conjunto interno de AutoMapping de Tiled: no forma parte del juego.
        if (fuente.contains("automap", Qt::CaseInsensitive))
            continue;

        leerTilesetExterno(tileset, QDir::cleanPath(fuente));

        // Tilesets cuyo .tsx está vacío: tablas verificadas (ver arriba).
        if (tileset.rutas.empty())
        {
            if (tileset.nombre.compare("plataformas", Qt::CaseInsensitive) == 0)
            {
                int id = 0;
                for (const char *nombre : IMAGENES_PLATAFORMAS)
                    tileset.rutas[id++] = QString(":/recursos/nivel2/escenario/plataformas/%1.png")
                                              .arg(QString::fromUtf8(nombre));
            }
            else if (tileset.nombre.compare("Decoracion", Qt::CaseInsensitive) == 0)
            {
                int id = 0;
                for (const char *nombre : IMAGENES_DECORACION)
                    tileset.rutas[id++] = QString(":/recursos/nivel2/escenario/decoracion/%1.png")
                                              .arg(QString::fromUtf8(nombre));
            }
            else if (tileset.nombre.compare("santuario", Qt::CaseInsensitive) == 0)
            {
                int id = 0;
                for (const char *ruta : IMAGENES_SANTUARIO)
                    tileset.rutas[id++] = QString::fromUtf8(ruta);
            }
        }
        tilesets.push_back(tileset);
    }

    // Se buscan de mayor a menor primer gid.
    std::sort(tilesets.begin(), tilesets.end(),
              [](const Tileset &a, const Tileset &b) { return a.primerGid > b.primerGid; });
}

void Nivel2::leerTilesetExterno(Tileset &tileset, const QString &rutaTsx)
{
    // El .tsx debe estar en recursos.qrc con la ruta relativa que usa el mapa.
    // Si no está o está vacío, no aporta imágenes.
    QFile archivo(":/" + rutaTsx);
    if (!archivo.open(QIODevice::ReadOnly))
        return;

    // Las imágenes del .tsx son relativas a la carpeta del propio .tsx.
    const QString carpeta = QFileInfo(rutaTsx).path();

    QXmlStreamReader lector(&archivo);
    int idActual = -1;
    while (!lector.atEnd())
    {
        lector.readNext();
        if (!lector.isStartElement())
            continue;

        if (lector.name() == QLatin1String("tile"))
        {
            idActual = lector.attributes().value("id").toInt();
        }
        else if (lector.name() == QLatin1String("image") && idActual >= 0)
        {
            const QString fuente = lector.attributes().value("source").toString();
            tileset.rutas[idActual] = ":/" + QDir::cleanPath(carpeta + "/" + fuente);
            idActual = -1;
        }
    }

    if (lector.hasError())
        throw errorMapa("No se pudo leer el tileset " + rutaTsx + ": " + lector.errorString());
    tileset.cantidadEnTsx = int(tileset.rutas.size());
}

QString Nivel2::rutaDeGid(int gid) const
{
    for (const Tileset &tileset : tilesets)   // ordenados de mayor a menor primer gid
    {
        if (gid < tileset.primerGid)
            continue;

        const int idLocal = gid - tileset.primerGid;
        auto encontrada = tileset.rutas.find(idLocal);
        if (encontrada != tileset.rutas.end())
            return encontrada->second;

        // Bloques_nivel2: al volver a añadir las 36 imágenes, Tiled les dio
        // los ids 72-107 (el mapa los usa), pero el .tsx guardado conserva
        // 0-35 en el mismo orden. Por eso id 72 + k es la imagen k.
        if (tileset.nombre.compare("Bloques_nivel2", Qt::CaseInsensitive) == 0
            && tileset.cantidadEnTsx > 0)
        {
            auto equivalente = tileset.rutas.find(idLocal % tileset.cantidadEnTsx);
            if (equivalente != tileset.rutas.end())
                return equivalente->second;
        }
        break;
    }

    throw errorMapa("El mapa del nivel 2 usa un gid sin imagen: " + QString::number(gid)
                    + "\n¿Están los .tsx de la carpeta mapas y sus PNG en recursos.qrc?");
}

void Nivel2::crearFondo(const QJsonObject &capa)
{
    const QImage imagen = cargarImagen(":/" + QDir::cleanPath(capa["image"].toString()));
    const double opacidad = capa["opacity"].toDouble(1.0);
    const bool repetirX = capa["repeatx"].toBool(false);
    const int inicioX = qRound(capa["offsetx"].toDouble(0.0) + capa["x"].toDouble(0.0));
    const int inicioY = qRound(capa["offsety"].toDouble(0.0) + capa["y"].toDouble(0.0));

    // Tamaño original, repetido en horizontal y con la opacidad de Tiled sobre negro.
    QPixmap lienzo(int(limites.width()), int(limites.height()));
    lienzo.fill(Qt::black);
    QPainter pintor(&lienzo);
    pintor.setOpacity(opacidad);

    if (repetirX)
    {
        int x = inicioX % imagen.width();
        if (x > 0)
            x -= imagen.width();
        for (; x < limites.width(); x += imagen.width())
            pintor.drawImage(x, inicioY, imagen);
    }
    else
    {
        pintor.drawImage(inicioX, inicioY, imagen);
    }
    pintor.end();

    QGraphicsPixmapItem *fondo = new QGraphicsPixmapItem(lienzo);
    fondo->setZValue(Profundidad::TERRENO - 100.0);
    agregarElemento(fondo);
}

void Nivel2::crearBloques(const QJsonObject &capa)
{
    if (capa.contains("encoding"))
        throw errorMapa("Capa de tiles comprimida no soportada: " + capa["name"].toString()
                        + ". Guarda el mapa con formato de capa CSV.");

    const QJsonArray datos = capa["data"].toArray();

    QPixmap lienzo(int(limites.width()), int(limites.height()));
    lienzo.fill(Qt::transparent);
    QPainter pintor(&lienzo);
    pintor.setOpacity(capa["opacity"].toDouble(1.0));

    // Cada bloque se ajusta a su celda de 32 x 32 (las imágenes escaladas se reutilizan).
    std::map<unsigned int, QImage> escaladas;

    for (int indice = 0; indice < datos.size() && indice < columnas * filas; ++indice)
    {
        const unsigned int gidCompleto = unsigned(datos[indice].toDouble());
        const int gid = int(gidCompleto & MASCARA_GID);
        if (gid == 0)
            continue;

        auto encontrada = escaladas.find(gidCompleto);
        if (encontrada == escaladas.end())
        {
            const QImage original = voltearSegunGid(cargarImagen(rutaDeGid(gid)), gidCompleto);
            encontrada = escaladas.emplace(gidCompleto,
                                           original.scaled(anchoTile, altoTile,
                                                           Qt::IgnoreAspectRatio,
                                                           Qt::SmoothTransformation)).first;
        }

        const int fila = indice / columnas;
        const int columna = indice % columnas;
        pintor.drawImage(columna * anchoTile, fila * altoTile, encontrada->second);
        solidos[std::size_t(indice)] = true;
    }
    pintor.end();

    QGraphicsPixmapItem *bloques = new QGraphicsPixmapItem(lienzo);
    bloques->setZValue(Profundidad::TERRENO);
    agregarElemento(bloques);
}

QGraphicsPixmapItem *Nivel2::crearSpriteObjeto(const QJsonObject &objeto, double profundidad)
{
    // Objeto con imagen de Tiled: (x, y) es su esquina inferior izquierda y la
    // imagen se estira a su ancho y alto. Se respetan los volteos.
    const unsigned int gidCompleto = unsigned(objeto["gid"].toDouble());
    const QImage original = voltearSegunGid(cargarImagen(rutaDeGid(int(gidCompleto & MASCARA_GID))),
                                            gidCompleto);
    const double ancho = objeto["width"].toDouble(original.width());
    const double alto = objeto["height"].toDouble(original.height());
    const QImage imagen = original.scaled(std::max(1, qRound(ancho)), std::max(1, qRound(alto)),
                                          Qt::IgnoreAspectRatio, Qt::SmoothTransformation);

    QGraphicsPixmapItem *sprite = new QGraphicsPixmapItem(QPixmap::fromImage(imagen));
    sprite->setPos(objeto["x"].toDouble(), objeto["y"].toDouble() - alto);
    // Dentro de una capa, lo que está más abajo se dibuja delante (orden
    // "topdown"), pero ningún objeto del mapa supera el tope de la decoración.
    sprite->setZValue(std::min(profundidad + objeto["y"].toDouble() * 0.01,
                               PROFUNDIDAD_MAXIMA_DECORACION));
    agregarElemento(sprite);
    return sprite;
}

void Nivel2::crearObjetosGraficos(const QJsonObject &capa, double profundidadBase,
                                  bool interactivos)
{
    // Decoración: solo se dibuja (no genera colisiones).
    for (const QJsonValue &valor : capa["objects"].toArray())
    {
        const QJsonObject objeto = valor.toObject();
        if (!objeto.contains("gid") || !objeto["visible"].toBool(true))
            continue;

        QGraphicsPixmapItem *sprite = crearSpriteObjeto(objeto, profundidadBase);
        if (!interactivos)
            continue;

        const QString nombre = objeto["name"].toString().trimmed();
        const QRectF rectangulo(objeto["x"].toDouble(),
                                objeto["y"].toDouble() - objeto["height"].toDouble(),
                                objeto["width"].toDouble(), objeto["height"].toDouble());
        if (nombre == "altar_acertijo")
        {
            rectanguloAltar = rectangulo;
        }
        else if (nombre == "vestigio_final")
        {
            // Imagen, escala y posición fijas; oculto hasta resolver el acertijo.
            spriteVestigio = sprite;
            rectanguloVestigio = rectangulo;
            spriteVestigio->setZValue(std::min(profundidadBase + 50.0, PROFUNDIDAD_MAXIMA_DECORACION));
            spriteVestigio->setVisible(false);

            // Resplandor dorado pulsante (gradiente radial detrás del vestigio).
            const double radio = std::max(rectangulo.width(), rectangulo.height()) * 0.85;
            const QPointF centro = rectangulo.center();
            QRadialGradient gradiente(centro, radio);
            gradiente.setColorAt(0.0, QColor(255, 226, 130, 210));
            gradiente.setColorAt(0.45, QColor(255, 190, 60, 110));
            gradiente.setColorAt(1.0, QColor(255, 170, 40, 0));
            haloVestigio = new QGraphicsEllipseItem(QRectF(centro.x() - radio, centro.y() - radio,
                                                           2.0 * radio, 2.0 * radio));
            haloVestigio->setBrush(QBrush(gradiente));
            haloVestigio->setPen(Qt::NoPen);
            haloVestigio->setTransformOriginPoint(centro);
            haloVestigio->setZValue(std::min(profundidadBase + 40.0, PROFUNDIDAD_MAXIMA_DECORACION - 1.0));
            haloVestigio->setVisible(false);
            agregarElemento(haloVestigio);
        }
    }
}

void Nivel2::crearPlataformas(const QJsonObject &capa)
{
    for (const QJsonValue &valor : capa["objects"].toArray())
    {
        const QJsonObject objeto = valor.toObject();
        if (!objeto.contains("gid") || !objeto["visible"].toBool(true))
            continue;

        const unsigned int gidCompleto = unsigned(objeto["gid"].toDouble());
        const QString ruta = rutaDeGid(int(gidCompleto & MASCARA_GID));
        const QSize tamanio(qRound(objeto["width"].toDouble()), qRound(objeto["height"].toDouble()));

        QImage imagen = voltearSegunGid(cargarImagen(ruta), gidCompleto);
        if (imagen.size() != tamanio && !tamanio.isEmpty())
            imagen = imagen.scaled(tamanio, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);

        const QPointF esquina(qRound(objeto["x"].toDouble()),
                              qRound(objeto["y"].toDouble()) - imagen.height());

        QGraphicsPixmapItem *sprite = new QGraphicsPixmapItem(QPixmap::fromImage(imagen));
        sprite->setZValue(Profundidad::SUPERFICIE);
        agregarElemento(sprite);

        const QString nombre = objeto["name"].toString().trimmed();
        ConfiguracionPlataforma configuracion{"", EjeMovimiento::Horizontal, 32.0, 0.0};
        for (const ConfiguracionPlataforma &candidata : CONFIGURACION_PLATAFORMAS)
        {
            if (nombre == QLatin1String(candidata.nombre))
                configuracion = candidata;
        }

        plataformas.push_back(new Plataforma(sprite, esquina, medirLosa(imagen),
                                             configuracion.eje, configuracion.amplitud,
                                             parametros.frecuenciaPlataformas,
                                             configuracion.fase));
    }
}

void Nivel2::leerPuntos(const QJsonObject &capa, bool rocas)
{
    for (const QJsonValue &valor : capa["objects"].toArray())
    {
        const QJsonObject objeto = valor.toObject();
        const QPointF punto(objeto["x"].toDouble(), objeto["y"].toDouble());
        if (rocas)
        {
            puntosRocas.push_back(punto);   // los siete puntos no tienen nombre
            continue;
        }
        // Algunos nombres traen espacios sobrantes ("spawn_guardian    ").
        const QString nombre = objeto["name"].toString().trimmed();
        if (!nombre.isEmpty())
            puntosAparicion[nombre] = punto;
    }
}

void Nivel2::leerActivadores(const QJsonObject &capa)
{
    for (const QJsonValue &valor : capa["objects"].toArray())
    {
        const QJsonObject objeto = valor.toObject();
        const QString nombre = objeto["name"].toString().trimmed();
        const QRectF zona(objeto["x"].toDouble(), objeto["y"].toDouble(),
                          objeto["width"].toDouble(), objeto["height"].toDouble());
        if (nombre == "inicio_derrumbe")
        {
            activadorInicio = zona;
        }
        else if (nombre == "fin_derrumbe")
        {
            activadorFin = zona;
            if (activadorFin.left() < X_FIN_DERRUMBE)   // corrección acordada
                activadorFin.moveLeft(X_FIN_DERRUMBE);
        }
    }
}

void Nivel2::leerColisionesExtra(const QJsonObject &capa)
{
    // Rectángulos sólidos opcionales (la capa está vacía en el mapa actual).
    for (const QJsonValue &valor : capa["objects"].toArray())
    {
        const QJsonObject objeto = valor.toObject();
        if (objeto.contains("gid") || objeto["point"].toBool(false)
            || objeto.contains("polygon") || objeto.contains("polyline"))
            continue;
        const QRectF zona(objeto["x"].toDouble(), objeto["y"].toDouble(),
                          objeto["width"].toDouble(), objeto["height"].toDouble());
        if (!zona.isEmpty())
            colisionesExtra.push_back(zona);
    }
}

void Nivel2::cargarEfectos()
{
    // Rocas: obstaculos/rocas f01_c01-c04 (cuatro formas distintas).
    for (int columna = 1; columna <= 4; ++columna)
    {
        imagenesRoca.push_back(cargarRecortada(
            QString(":/recursos/nivel2/obstaculos/rocas/f01_c%1.png").arg(columna, 2, 10, QChar('0')),
            TAMANIO_ROCA));
    }

    // Polvo al romperse: efectos/rocas f01_c02-c06 (c01 es la roca entera).
    // Todo el lienzo con un único factor, apoyado en la línea del suelo.
    for (int columna = 2; columna <= 6; ++columna)
    {
        const QImage imagen = cargarImagen(
            QString(":/recursos/nivel2/efectos/rocas/f01_c%1.png").arg(columna, 2, 10, QChar('0')));
        const double factor = ANCHO_EFECTO_ROCA / imagen.width();
        const QImage escalada = imagen.scaled(qRound(imagen.width() * factor),
                                              qRound(imagen.height() * factor),
                                              Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
        efectoRoca.fotogramas.push_back(QPixmap::fromImage(escalada));
        efectoRoca.desplazamientos.push_back(QPointF(-escalada.width() / 2.0,
                                                     -BASE_EFECTO_ROCA * factor));
    }
    efectoRoca.segundosPorFotograma = 0.07;

    // Hana Hana contra el guardián: efectos/hana_ataque f01_c01-c06.
    for (int columna = 1; columna <= 6; ++columna)
    {
        const QImage imagen = cargarImagen(
            QString(":/recursos/nivel2/efectos/hana_ataque/f01_c%1.png").arg(columna, 2, 10, QChar('0')));
        const double factor = ALTO_EFECTO_HANA / imagen.height();
        const QImage escalada = imagen.scaled(qRound(imagen.width() * factor),
                                              qRound(imagen.height() * factor),
                                              Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
        animacionHana.fotogramas.push_back(QPixmap::fromImage(escalada));
        animacionHana.desplazamientos.push_back(QPointF(-escalada.width() / 2.0,
                                                        -escalada.height()));
    }
    animacionHana.segundosPorFotograma = SEGUNDOS_FOTOGRAMA_HANA;

    efectoHana = new QGraphicsPixmapItem();
    efectoHana->setZValue(8500.0);
    efectoHana->setVisible(false);
    agregarElemento(efectoHana);
}

// ===========================================================================
// Derrumbe del templo y rocas
// ===========================================================================

void Nivel2::comprobarActivadores()
{
    const double x = robin->obtenerPosicion().x();

    if (derrumbe == EstadoDerrumbe::Inactivo && x >= activadorInicio.left())
        iniciarDerrumbe();
    else if (derrumbe == EstadoDerrumbe::Activo && x >= activadorFin.left())
        terminarDerrumbe();

    // Al llegar a la arena, el guardián despierta (una vez por intento).
    if (!arenaAnunciada && !guardianDerrotado && derrumbe == EstadoDerrumbe::Superado
        && x >= X_FIN_DERRUMBE + 8.0 && robin->estaEnSuelo())
    {
        arenaAnunciada = true;
        hablarRobin({"¡El guardián volvió a levantarse con las piedras del templo!",
                     "Se mueve como si recordara nuestra pelea...\n("
                         + guardian->describirAprendizaje() + ")",
                     "Tengo que derrotarlo antes de acercarme al altar."});
    }
}

void Nivel2::iniciarDerrumbe()
{
    derrumbe = EstadoDerrumbe::Activo;
    tiempoRestante = parametros.tiempoEscape;
    tiempoSiguienteRoca = PRIMERA_OLEADA;
    tiempoTemblor = 0.0;
    robin->detener();
    // El diálogo pausa el nivel: el tiempo empieza a contar al cerrarlo.
    hablarRobin({"¡El techo se está viniendo abajo!",
                 QString("Tengo %1 segundos para cruzar antes de que el templo se derrumbe.")
                     .arg(int(parametros.tiempoEscape))});
}

void Nivel2::terminarDerrumbe()
{
    derrumbe = EstadoDerrumbe::Superado;
    eliminarRocas();
    tiempoTemblor = 0.0;
    actualizarTemporizador();
    mostrarAviso("¡A salvo del derrumbe!");
}

void Nivel2::actualizarDerrumbe(double dt)
{
    if (derrumbe != EstadoDerrumbe::Activo)
        return;

    tiempoRestante = std::max(0.0, tiempoRestante - dt);
    tiempoTemblor += dt;

    // Oleadas: cada intervalo se programan varias rocas.
    tiempoSiguienteRoca -= dt;
    if (tiempoSiguienteRoca <= 0.0)
    {
        generarOleada();
        tiempoSiguienteRoca += parametros.intervaloOleada;
    }

    // Las rocas de la oleada aparecen escalonadas.
    for (auto it = rocasPendientes.begin(); it != rocasPendientes.end();)
    {
        it->retraso -= dt;
        if (it->retraso <= 0.0)
        {
            crearRoca(it->origen);
            it = rocasPendientes.erase(it);
        }
        else
        {
            ++it;
        }
    }
}

void Nivel2::generarOleada()
{
    if (puntosRocas.empty() || imagenesRoca.empty())
        return;

    QRandomGenerator *azar = QRandomGenerator::global();
    int cantidad = parametros.rocasMinimas
                   + azar->bounded(parametros.rocasMaximas - parametros.rocasMinimas + 1);
    cantidad = std::min(cantidad, MAXIMO_ROCAS - int(rocas.size() + rocasPendientes.size()));
    if (cantidad <= 0)
        return;

    // Puntos de Tiled visibles en pantalla, separados en dos grupos:
    //   1. por delante de Robin (hasta 480 px), los más útiles;
    //   2. el resto de los visibles.
    // Los puntos fuera de la vista solo se usan si no hay ninguno visible.
    const double x = robin->obtenerPosicion().x();
    const QRectF vista = obtenerAreaCamara().adjusted(MARGEN_PANTALLA, 0.0, -MARGEN_PANTALLA, 0.0);
    std::vector<QPointF> delante;
    std::vector<QPointF> visibles;
    for (const QPointF &punto : puntosRocas)
    {
        if (punto.x() < vista.left() || punto.x() > vista.right())
            continue;
        const double distancia = punto.x() - x;
        if (qAbs(distancia) < DISTANCIA_MINIMA_ROBIN)
            continue;
        if (distancia > 0.0 && distancia <= DELANTE_MAXIMO)
            delante.push_back(punto);
        else
            visibles.push_back(punto);
    }
    if (delante.empty() && visibles.empty())
        return;   // ningún punto a la vista: no se gastan rocas fuera de pantalla

    // Orden aleatorio dentro de cada grupo; primero los de delante.
    auto barajar = [azar](std::vector<QPointF> &puntos) {
        for (int i = int(puntos.size()) - 1; i > 0; --i)
            std::swap(puntos[std::size_t(i)], puntos[std::size_t(azar->bounded(i + 1))]);
    };
    barajar(delante);
    barajar(visibles);
    std::vector<QPointF> orden = delante;
    orden.insert(orden.end(), visibles.begin(), visibles.end());

    // Cada roca en un punto distinto; si hay menos puntos que rocas se
    // repiten, desplazadas. Aparecen escalonadas para no caer a la vez.
    for (int i = 0; i < cantidad; ++i)
    {
        QPointF origen = orden[std::size_t(i) % orden.size()];
        origen.rx() += (azar->generateDouble() * 2.0 - 1.0) * DESVIO_PUNTO;
        const double retraso = i * ESCALONAMIENTO_OLEADA + azar->generateDouble() * ESCALONAMIENTO_AZAR;
        rocasPendientes.push_back({retraso, origen});
    }
}

void Nivel2::crearRoca(const QPointF &origen)
{
    if (int(rocas.size()) >= MAXIMO_ROCAS)
        return;

    QRandomGenerator *azar = QRandomGenerator::global();
    const QPixmap &imagen = imagenesRoca[std::size_t(azar->bounded(int(imagenesRoca.size())))];
    const QPointF velocidad((azar->generateDouble() * 2.0 - 1.0) * VELOCIDAD_LATERAL_ROCA, 0.0);
    rocas.push_back(new Roca(escena, imagen, &efectoRoca, origen, velocidad));
}

void Nivel2::actualizarRocas(double paso)
{
    const QRectF cuerpoRobin = cajaCuerpo(robin->obtenerPosicion());

    for (Roca *roca : rocas)
    {
        if (roca->obtenerEstado() == EstadoRoca::Rompiendose)
        {
            roca->actualizarEfecto(paso);
            continue;
        }
        if (roca->obtenerEstado() != EstadoRoca::Cayendo)
            continue;

        const QPointF anterior = roca->obtenerPosicion();
        const double bordeInferiorAnterior = roca->obtenerCaja().bottom();
        roca->aplicarGravedad(paso);
        roca->avanzar(paso);

        // Choque con el terreno.
        const QRectF caja = roca->obtenerCaja();
        if (haySolido(caja))
        {
            const int fila = int(std::floor((caja.bottom() - EPSILON) / altoTile));
            const double ySuelo = fila * altoTile;
            if (roca->obtenerVelocidad().y() > 0.0 && bordeInferiorAnterior <= ySuelo + 1.0)
            {
                // Desde arriba: rebote inelástico vy' = -e · vy.
                if (!roca->rebotarEnSuelo(ySuelo))
                    roca->romper();
            }
            else
            {
                // De lado: vuelve a su posición anterior en x y rebota contra la pared.
                roca->establecerPosicion(QPointF(anterior.x(), roca->obtenerPosicion().y()));
                roca->rebotarEnPared();
                if (haySolido(roca->obtenerCaja()))
                    roca->romper();   // encajada en el terreno: se deshace
            }
        }

        // Daña a Robin una sola vez y se rompe.
        if (roca->obtenerEstado() == EstadoRoca::Cayendo && !roca->yaGolpeoARobin()
            && robin->estaVivo() && roca->obtenerCaja().intersects(cuerpoRobin))
        {
            roca->marcarGolpeARobin();
            robin->recibirGolpe(parametros.danioRoca);   // respeta la invulnerabilidad
            roca->romper();
        }

        // Fuera del mapa (cayó por un precipicio).
        if (roca->obtenerPosicion().y() > limites.bottom() + 60.0)
            roca->terminar();
    }

    // Se liberan las rocas terminadas (sin acumulación).
    for (auto it = rocas.begin(); it != rocas.end();)
    {
        if ((*it)->obtenerEstado() == EstadoRoca::Terminada)
        {
            delete *it;
            it = rocas.erase(it);
        }
        else
        {
            ++it;
        }
    }
}

void Nivel2::eliminarRocas()
{
    for (Roca *roca : rocas)
        delete roca;
    rocas.clear();
    rocasPendientes.clear();
}

void Nivel2::actualizarTemporizador()
{
    if (textoTemporizador == nullptr)
    {
        const QRectF pantalla = areaPantalla();
        fondoTemporizador = new QGraphicsRectItem(QRectF(pantalla.right() - 186.0, 12.0, 172.0, 34.0));
        fondoTemporizador->setBrush(QColor(20, 20, 20, 190));
        fondoTemporizador->setPen(QPen(QColor(205, 180, 120), 1.5));
        fondoTemporizador->setZValue(Profundidad::INTERFAZ + 2);
        agregarElementoInterfaz(fondoTemporizador);

        textoTemporizador = new QGraphicsSimpleTextItem();
        QFont fuente;
        fuente.setPointSize(13);
        fuente.setBold(true);
        textoTemporizador->setFont(fuente);
        textoTemporizador->setPos(pantalla.right() - 176.0, 17.0);
        textoTemporizador->setZValue(Profundidad::INTERFAZ + 3);
        agregarElementoInterfaz(textoTemporizador);
    }

    const bool visible = derrumbe == EstadoDerrumbe::Activo;
    fondoTemporizador->setVisible(visible);
    textoTemporizador->setVisible(visible);
    if (!visible)
        return;

    textoTemporizador->setText(QString("Escape: %1 s").arg(tiempoRestante, 0, 'f', 1));
    textoTemporizador->setBrush(tiempoRestante <= SEGUNDOS_AVISO_TIEMPO ? QColor(255, 90, 70)
                                                                         : QColor(250, 230, 160));
}

// ===========================================================================
// Combate (reglas del nivel 1 adaptadas a la vista lateral)
// ===========================================================================

void Nivel2::atacar()
{
    if (!robin->iniciarAtaque())
        return;   // en enfriamiento o realizando otra acción

    if (guardian == nullptr || guardianDerrotado)
        return;

    // Alcanza si el guardián está cerca, a la misma altura y delante de Robin.
    const QPointF diferencia = guardian->obtenerPosicion() - robin->obtenerPosicion();
    const double frente = robin->obtenerVectorOrientacion().x();
    const bool delante = diferencia.x() * frente > -ANCHO_GUARDIAN / 2.0;
    if (qAbs(diferencia.x()) <= ALCANCE_ATAQUE && qAbs(diferencia.y()) <= ALTURA_VERTICAL_COMBATE
        && delante)
    {
        if (!guardian->recibirAtaque(TipoAtaque::Normal, DANIO_ATAQUE))
            mostrarAviso("¡El guardián esquivó el golpe!");
    }
}

void Nivel2::usarHanaHana()
{
    if (!robin->puedeActuar() || hanaActiva)
        return;

    const bool objetivo = guardian != nullptr && !guardianDerrotado
        && qAbs(guardian->obtenerPosicion().x() - robin->obtenerPosicion().x()) <= ALCANCE_ATAQUE_HANA
        && qAbs(guardian->obtenerPosicion().y() - robin->obtenerPosicion().y()) <= ALCANCE_ATAQUE_HANA;

    // Sin objetivo, en enfriamiento o sin energía: aviso breve y no se gasta nada.
    if (!objetivo)
    {
        mostrarAviso("Hana Hana: no hay ningún objetivo al alcance");
        return;
    }
    if (robin->especialEnEnfriamiento())
    {
        mostrarAviso(QString("Hana Hana en enfriamiento: %1 s")
                         .arg(robin->obtenerEnfriamientoEspecial(), 0, 'f', 1));
        return;
    }
    if (!robin->consumirEnergia(COSTE_HANA_HANA))
    {
        mostrarAviso(QString("Energía insuficiente: %1 / %2")
                         .arg(int(robin->obtenerEnergia()))
                         .arg(int(COSTE_HANA_HANA)));
        return;
    }

    robin->iniciarEspecial();

    // Las manos brotan donde estaba el guardián; el daño se decide en el
    // fotograma de impacto según si sigue allí (puede apartarse o esquivar).
    puntoImpactoHana = guardian->obtenerPosicion();
    efectoHana->setPixmap(animacionHana.fotogramas.front());
    efectoHana->setOffset(animacionHana.desplazamientos.front());
    efectoHana->setPos(puntoImpactoHana);
    efectoHana->setVisible(true);
    fotogramaHana = 0;
    tiempoHana = 0.0;
    danioHanaAplicado = false;
    hanaActiva = true;
}

void Nivel2::actualizarAtaqueHana(double dt)
{
    if (!hanaActiva)
        return;

    tiempoHana += dt;
    while (tiempoHana >= animacionHana.segundosPorFotograma)
    {
        tiempoHana -= animacionHana.segundosPorFotograma;
        ++fotogramaHana;

        if (fotogramaHana >= int(animacionHana.fotogramas.size()))
        {
            efectoHana->setVisible(false);
            hanaActiva = false;
            return;
        }
        efectoHana->setPixmap(animacionHana.fotogramas[std::size_t(fotogramaHana)]);
        efectoHana->setOffset(animacionHana.desplazamientos[std::size_t(fotogramaHana)]);

        if (fotogramaHana == FOTOGRAMA_IMPACTO_HANA && !danioHanaAplicado)
        {
            danioHanaAplicado = true;
            if (guardian == nullptr || guardianDerrotado)
                continue;

            if (qAbs(guardian->obtenerPosicion().x() - puntoImpactoHana.x()) <= RADIO_IMPACTO_HANA)
            {
                if (!guardian->recibirAtaque(TipoAtaque::Especial, DANIO_ATAQUE_HANA))
                    mostrarAviso("¡El guardián esquivó las manos!");
            }
            else
            {
                mostrarAviso("¡El guardián se apartó a tiempo!");
            }
        }
    }
}

void Nivel2::actualizarGuardian(double dt)
{
    if (guardian == nullptr)
        return;

    // Hasta que Robin entra en la arena, el guardián solo patrulla.
    const QPointF posicionRobin = arenaAnunciada ? robin->obtenerPosicion()
                                                 : QPointF(-100000.0, robin->obtenerPosicion().y());
    const bool vulnerable = robin->estaVivo() && !robin->esInvulnerable();

    // Percepción -> razonamiento -> acción (aprendizaje en recibirAtaque).
    guardian->percibir(posicionRobin, vulnerable);
    guardian->razonar();
    guardian->actualizar(dt);

    // El golpe solo daña si Robin sigue a su alcance en el fotograma de impacto.
    if (guardian->golpeEnEsteMomento() && robin->estaVivo())
    {
        const QPointF diferencia = robin->obtenerPosicion() - guardian->obtenerPosicion();
        if (qAbs(diferencia.x()) <= guardian->obtenerRangoAtaque() + MARGEN_GOLPE_GUARDIAN
            && qAbs(diferencia.y()) <= ALTURA_VERTICAL_COMBATE && !robin->esInvulnerable())
        {
            robin->recibirGolpe(guardian->obtenerDanio());
            guardian->registrarGolpeAcertado();
        }
    }

    if (guardian->estaDerrotado() && !guardianDerrotado)
    {
        guardianDerrotado = true;
        hablarRobin({"El guardián volvió a convertirse en piedra.",
                     "Ahora nada me impide examinar el altar."});
    }
}

void Nivel2::actualizarBarraGuardian()
{
    if (barraGuardian == nullptr)
    {
        fondoBarraGuardian = new QGraphicsRectItem(QRectF(-36.0, 0.0, 72.0, 7.0));
        fondoBarraGuardian->setBrush(QColor(20, 20, 20, 200));
        fondoBarraGuardian->setPen(QPen(QColor(205, 180, 120), 1.0));
        fondoBarraGuardian->setZValue(8600.0);
        agregarElemento(fondoBarraGuardian);

        barraGuardian = new QGraphicsRectItem(QRectF(-35.0, 1.0, 70.0, 5.0));
        barraGuardian->setBrush(QColor(200, 60, 50));
        barraGuardian->setPen(Qt::NoPen);
        barraGuardian->setZValue(8601.0);
        agregarElemento(barraGuardian);
    }

    const bool visible = guardian != nullptr && arenaAnunciada && !guardianDerrotado;
    fondoBarraGuardian->setVisible(visible);
    barraGuardian->setVisible(visible);
    if (!visible)
        return;

    const QPointF base = guardian->obtenerPosicion();
    const QPointF sobreLaCabeza(base.x(), base.y() - ALTO_GUARDIAN - 22.0);
    fondoBarraGuardian->setPos(sobreLaCabeza);
    barraGuardian->setPos(sobreLaCabeza);
    const double fraccion = guardian->obtenerVidaMaxima() > 0
        ? qBound(0.0, double(guardian->obtenerVida()) / guardian->obtenerVidaMaxima(), 1.0)
        : 0.0;
    barraGuardian->setRect(QRectF(-35.0, 1.0, 70.0 * fraccion, 5.0));
}

// ===========================================================================
// Altar, acertijo y vestigio
// ===========================================================================

void Nivel2::hablarRobin(const std::vector<QString> &paginas)
{
    mostrarDialogo(NOMBRE_ROBIN, RETRATO_PENSATIVA, paginas);
}

bool Nivel2::cercaDelAltar() const
{
    const QPointF pies = robin->obtenerPosicion();
    return pies.x() >= rectanguloAltar.left() - MARGEN_ALTAR
           && pies.x() <= rectanguloAltar.right() + MARGEN_ALTAR
           && qAbs(pies.y() - rectanguloAltar.bottom()) <= 48.0;
}

void Nivel2::interactuar()
{
    if (!cercaDelAltar())
        return;

    // El combate no se puede evitar: el altar exige derrotar al guardián.
    if (!guardianDerrotado)
    {
        hablarRobin({"El guardián no me dejará examinar el altar.",
                     "Primero tengo que derrotarlo."});
        return;
    }
    if (!puzzle.estaResuelto())
    {
        abrirAcertijo();
        return;
    }
    if (vestigioVisible && !vestigioRecogido)
        recogerVestigio();
}

void Nivel2::crearInterfazAcertijo()
{
    const QRectF pantalla = areaPantalla();
    const double z = Profundidad::INTERFAZ + 20.0;

    auto agregar = [this](QGraphicsItem *item, double profundidad) {
        item->setZValue(profundidad);
        item->setVisible(false);
        agregarElementoInterfaz(item);
        itemsAcertijo.push_back(item);
    };
    auto crearTexto = [&](const QString &texto, int puntos, const QColor &color,
                          double centroX, double y) {
        QGraphicsSimpleTextItem *item = new QGraphicsSimpleTextItem(texto);
        QFont fuente;
        fuente.setPointSize(puntos);
        fuente.setBold(true);
        item->setFont(fuente);
        item->setBrush(color);
        item->setPos(centroX - item->boundingRect().width() / 2.0, y);
        agregar(item, z + 3.0);
        return item;
    };

    QGraphicsRectItem *velo = new QGraphicsRectItem(pantalla);
    velo->setBrush(QColor(0, 0, 0, 160));
    velo->setPen(Qt::NoPen);
    agregar(velo, z);

    const QRectF panel(pantalla.center().x() - 370.0, 50.0, 740.0, 520.0);
    QGraphicsRectItem *fondo = new QGraphicsRectItem(panel);
    fondo->setBrush(QColor(44, 32, 22, 240));
    fondo->setPen(QPen(QColor(215, 180, 100), 2.5));
    agregar(fondo, z + 1.0);

    crearTexto("El acertijo del altar", 18, QColor(250, 225, 150), panel.center().x(), 66.0);
    crearTexto("Asocia cada pieza arqueológica con su símbolo", 11, QColor(230, 215, 185),
               panel.center().x(), 100.0);

    // Piezas (fila superior)
    for (int i = 0; i < 3; ++i)
    {
        const double centroX = panel.center().x() + (i - 1) * 230.0;

        marcosPiezas[std::size_t(i)] = new QGraphicsRectItem(QRectF(centroX - 85.0, 130.0, 170.0, 170.0));
        marcosPiezas[std::size_t(i)]->setBrush(QColor(70, 52, 36));
        agregar(marcosPiezas[std::size_t(i)], z + 2.0);

        const QPixmap imagen = cargarRecortada(
            QString("%1/f01_c%2.png").arg(CARPETA_PIEZAS).arg(i + 1, 2, 10, QChar('0')), 140.0);
        QGraphicsPixmapItem *pieza = new QGraphicsPixmapItem(imagen);
        pieza->setPos(centroX - imagen.width() / 2.0, 215.0 - imagen.height() / 2.0);
        agregar(pieza, z + 3.0);

        etiquetasPiezas[std::size_t(i)] = crearTexto("?", 13, QColor(250, 230, 160), centroX, 308.0);
    }

    // Símbolos (fila inferior, en otro orden)
    crearTexto("Símbolos", 11, QColor(230, 215, 185), panel.center().x(), 352.0);
    for (int i = 0; i < 3; ++i)
    {
        const double centroX = panel.center().x() + (i - 1) * 230.0;
        marcosSimbolos[std::size_t(i)] = new QGraphicsRectItem(QRectF(centroX - 80.0, 380.0, 160.0, 52.0));
        marcosSimbolos[std::size_t(i)]->setBrush(QColor(70, 52, 36));
        agregar(marcosSimbolos[std::size_t(i)], z + 2.0);
        crearTexto(nombreSimbolo(ORDEN_SIMBOLOS[std::size_t(i)]), 15, QColor(250, 230, 160),
                   centroX, 392.0);
    }

    textoRespuesta = crearTexto(" ", 12, QColor(250, 230, 160), panel.center().x(), 455.0);
    textoInstrucciones = crearTexto("A / D: elegir     E: confirmar     J: salir", 10,
                                    QColor(200, 190, 170), panel.center().x(), 530.0);
}

void Nivel2::abrirAcertijo()
{
    if (itemsAcertijo.empty())
        crearInterfazAcertijo();

    acertijoAbierto = true;
    eligiendoSimbolo = false;
    piezaElegida = -1;
    tiempoDestello = 0.0;
    piezaConError = -1;
    simboloConError = -1;
    cursorAcertijo = 0;
    while (cursorAcertijo < 2 && puzzle.piezaAsociada(cursorAcertijo))
        ++cursorAcertijo;

    robin->detener();
    for (QGraphicsItem *item : itemsAcertijo)
        item->setVisible(true);
    cambiarTextoCentrado(textoRespuesta, "Elige una pieza");
    textoRespuesta->setBrush(QColor(250, 230, 160));
    actualizarInterfazAcertijo(0.0);
}

void Nivel2::cerrarAcertijo()
{
    acertijoAbierto = false;
    for (QGraphicsItem *item : itemsAcertijo)
        item->setVisible(false);
}

void Nivel2::moverCursorAcertijo(int paso)
{
    if (tiempoCierreAcertijo > 0.0)
        return;

    if (eligiendoSimbolo)
    {
        cursorAcertijo = (cursorAcertijo + paso + 3) % 3;
        return;
    }

    // Entre las piezas aún sin asociar.
    for (int intentos = 0; intentos < 3; ++intentos)
    {
        cursorAcertijo = (cursorAcertijo + paso + 3) % 3;
        if (!puzzle.piezaAsociada(cursorAcertijo))
            return;
    }
}

void Nivel2::confirmarAcertijo()
{
    if (tiempoCierreAcertijo > 0.0)
        return;

    // 1. Selección de la pieza.
    if (!eligiendoSimbolo)
    {
        if (puzzle.piezaAsociada(cursorAcertijo))
            return;
        piezaElegida = cursorAcertijo;
        eligiendoSimbolo = true;
        cursorAcertijo = 0;
        cambiarTextoCentrado(textoRespuesta, "¿Qué símbolo le corresponde?");
        textoRespuesta->setBrush(QColor(250, 230, 160));
        return;
    }

    // 2. Selección del símbolo.
    const Simbolo simbolo = ORDEN_SIMBOLOS[std::size_t(cursorAcertijo)];
    const ResultadoPuzzle resultado = puzzle.asociar(piezaElegida, simbolo);

    if (resultado == ResultadoPuzzle::Incorrecto)
    {
        piezaConError = piezaElegida;
        simboloConError = cursorAcertijo;
        tiempoDestello = 0.7;
        cambiarTextoCentrado(textoRespuesta, "No corresponde. Puedes intentarlo de nuevo.");
        textoRespuesta->setBrush(QColor(255, 110, 90));
        eligiendoSimbolo = false;
        cursorAcertijo = piezaElegida;
        return;
    }

    if (resultado == ResultadoPuzzle::Correcto || resultado == ResultadoPuzzle::Completado)
    {
        cambiarTextoCentrado(etiquetasPiezas[std::size_t(piezaElegida)], nombreSimbolo(simbolo));
        eligiendoSimbolo = false;
        textoRespuesta->setBrush(QColor(120, 230, 130));

        if (resultado == ResultadoPuzzle::Completado)
        {
            cambiarTextoCentrado(textoRespuesta, "¡Las tres piezas encajan en el altar!");
            tiempoCierreAcertijo = 1.2;
            return;
        }

        cambiarTextoCentrado(textoRespuesta, "¡Correcto! Elige otra pieza");
        cursorAcertijo = 0;
        while (cursorAcertijo < 2 && puzzle.piezaAsociada(cursorAcertijo))
            ++cursorAcertijo;
    }
}

void Nivel2::actualizarInterfazAcertijo(double dt)
{
    tiempoDestello = std::max(0.0, tiempoDestello - dt);

    if (tiempoCierreAcertijo > 0.0)
    {
        tiempoCierreAcertijo -= dt;
        if (tiempoCierreAcertijo <= 0.0)
        {
            tiempoCierreAcertijo = 0.0;
            cerrarAcertijo();
            mostrarVestigio();
            return;
        }
    }

    const QColor dorado(255, 215, 90);
    const QColor verde(110, 220, 120);
    const QColor rojo(240, 80, 60);
    const QColor apagado(120, 100, 80);
    const bool destello = tiempoDestello > 0.0;

    for (int i = 0; i < 3; ++i)
    {
        QPen borde(apagado, 2.0);
        if (puzzle.piezaAsociada(i))
            borde = QPen(verde, 3.0);
        else if (destello && i == piezaConError)
            borde = QPen(rojo, 4.0);
        else if ((!eligiendoSimbolo && i == cursorAcertijo) || (eligiendoSimbolo && i == piezaElegida))
            borde = QPen(dorado, 4.0);
        marcosPiezas[std::size_t(i)]->setPen(borde);

        QPen bordeSimbolo(apagado, 2.0);
        if (destello && i == simboloConError)
            bordeSimbolo = QPen(rojo, 4.0);
        else if (eligiendoSimbolo && i == cursorAcertijo)
            bordeSimbolo = QPen(dorado, 4.0);
        marcosSimbolos[std::size_t(i)]->setPen(bordeSimbolo);
    }
}

void Nivel2::mostrarVestigio()
{
    vestigioVisible = true;
    tiempoBrillo = 0.0;
    spriteVestigio->setVisible(true);
    haloVestigio->setVisible(true);
    hablarRobin({"Las piezas encajaron... ¡el vestigio apareció sobre el altar!",
                 "Puedo tomarlo (E)."});
}

void Nivel2::actualizarVestigio(double dt)
{
    if (!vestigioVisible || vestigioRecogido)
        return;

    // Resplandor dorado pulsante; la imagen del vestigio no cambia.
    tiempoBrillo += dt;
    const double pulso = qSin(2.0 * M_PI * FRECUENCIA_BRILLO * tiempoBrillo);
    haloVestigio->setOpacity(0.6 + 0.35 * pulso);
    haloVestigio->setScale(1.0 + 0.07 * pulso);
}

void Nivel2::recogerVestigio()
{
    vestigioRecogido = true;
    spriteVestigio->setVisible(false);
    haloVestigio->setVisible(false);
    robin->detener();
    hablarRobin({"El vestigio de Teyuna... por fin lo tengo.",
                 "Las montañas, el agua y el sol: la memoria de quienes vivieron aquí.",
                 "Debo sacarlo del templo y contar su historia."});
    finalPendiente = true;   // al cerrar el diálogo comienza el fundido
}

void Nivel2::actualizarFinal(double dt)
{
    if (finalPendiente && !dialogoAbierto())
    {
        finalPendiente = false;
        fundiendo = true;
        tiempoFundido = 0.0;
        fundido->setVisible(true);
    }

    if (!fundiendo)
        return;

    tiempoFundido += dt;
    fundido->setOpacity(std::min(1.0, tiempoFundido / DURACION_FUNDIDO));
    if (tiempoFundido >= DURACION_FUNDIDO)
    {
        fundiendo = false;
        finalizado = true;   // Juego emite nivelFinalizado(2) una sola vez
    }
}

// ===========================================================================
// Depuración (F1)
// ===========================================================================

void Nivel2::alternarDepuracion()
{
    depuracion = !depuracion;
    if (depuracion && itemsDepuracion.empty())
        crearDepuracion();

    for (QGraphicsItem *item : itemsDepuracion)
        item->setVisible(depuracion);
    actualizarDepuracionNivel();
}

void Nivel2::crearDepuracion()
{
    auto agregar = [this](QGraphicsItem *item, double extra) {
        item->setZValue(Profundidad::DEPURACION + extra);
        agregarElemento(item);
        itemsDepuracion.push_back(item);
    };

    // Bloques sólidos agrupados por tramos horizontales de cada fila.
    for (int fila = 0; fila < filas; ++fila)
    {
        int columna = 0;
        while (columna < columnas)
        {
            if (!celdaSolida(columna, fila))
            {
                ++columna;
                continue;
            }
            const int inicio = columna;
            while (columna < columnas && celdaSolida(columna, fila))
                ++columna;

            QGraphicsRectItem *tramo = new QGraphicsRectItem(
                inicio * anchoTile, fila * altoTile, (columna - inicio) * anchoTile, altoTile);
            tramo->setPen(QPen(QColor(255, 40, 40), 1.0));
            tramo->setBrush(QColor(255, 40, 40, 60));
            agregar(tramo, 0.0);
        }
    }

    // Activadores (magenta), arena del guardián (cian) y puntos de rocas (amarillo).
    for (const QRectF &zona : {activadorInicio, activadorFin})
    {
        QGraphicsRectItem *activador = new QGraphicsRectItem(zona);
        activador->setPen(QPen(QColor(255, 60, 255), 2.0));
        activador->setBrush(QColor(255, 60, 255, 40));
        agregar(activador, 0.5);
    }
    QGraphicsRectItem *arena = new QGraphicsRectItem(
        QRectF(arenaMinima, puntoGuardian.y() - 4.0, arenaMaxima - arenaMinima, 4.0));
    arena->setPen(QPen(QColor(60, 220, 255), 1.0));
    arena->setBrush(QColor(60, 220, 255, 120));
    agregar(arena, 0.5);
    for (const QPointF &punto : puntosRocas)
    {
        QGraphicsRectItem *marca = new QGraphicsRectItem(QRectF(punto.x() - 4.0, punto.y() - 4.0, 8.0, 8.0));
        marca->setPen(QPen(QColor(255, 220, 60), 1.0));
        agregar(marca, 0.5);
    }

    // Plataformas: recorrido completo (punteado) y superficie actual (verde).
    for (Plataforma *plataforma : plataformas)
    {
        QGraphicsRectItem *recorrido = new QGraphicsRectItem(plataforma->obtenerRecorridoSuperficie());
        recorrido->setPen(QPen(QColor(255, 220, 60), 1.0, Qt::DashLine));
        agregar(recorrido, 0.0);

        QGraphicsRectItem *superficie = new QGraphicsRectItem();
        superficie->setPen(QPen(QColor(60, 220, 90), 1.0));
        superficie->setBrush(QColor(60, 220, 90, 90));
        agregar(superficie, 1.0);
        superficiesDepuracion.push_back(superficie);
    }

    cuerpoDepuracion = new QGraphicsRectItem();
    cuerpoDepuracion->setPen(QPen(QColor(40, 160, 255), 1.0));
    cuerpoDepuracion->setBrush(QColor(40, 160, 255, 90));
    agregar(cuerpoDepuracion, 2.0);
}

void Nivel2::actualizarDepuracionNivel()
{
    if (!depuracion || cuerpoDepuracion == nullptr || robin == nullptr)
        return;

    for (std::size_t i = 0; i < plataformas.size() && i < superficiesDepuracion.size(); ++i)
        superficiesDepuracion[i]->setRect(plataformas[i]->obtenerSuperficie());

    cuerpoDepuracion->setRect(cajaCuerpo(robin->obtenerPosicion()));
}

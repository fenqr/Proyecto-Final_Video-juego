#include "nivel1.h"
#include "robin.h"

#include <QColor>
#include <QGraphicsPixmapItem>
#include <QGraphicsScene>
#include <QPainter>
#include <cstring>
#include <iterator>
#include <stdexcept>
#include <string>

namespace
{
constexpr double ANCHO_ESCENA = Nivel1::COLUMNAS * Nivel1::TAMANIO_CELDA;   // 960
constexpr double ALTO_ESCENA = Nivel1::FILAS * Nivel1::TAMANIO_CELDA;       // 640

// Robin aparece sobre el camino de entrada (columna 15), cerca del borde inferior.
constexpr double INICIO_X = 15 * Nivel1::TAMANIO_CELDA + Nivel1::TAMANIO_CELDA / 2.0;   // 496
constexpr double INICIO_Y = ALTO_ESCENA - 40.0;

// Rutas reales de recursos.qrc, en el mismo orden que el enum TexturaTerreno.
const char *const RUTAS_TERRENO[] = {
    ":/recursos/nivel1/escenario/terreno_tiles/camino_cruce.png",
    ":/recursos/nivel1/escenario/terreno_tiles/camino_este_sur_1.png",
    ":/recursos/nivel1/escenario/terreno_tiles/camino_este_sur_2.png",
    ":/recursos/nivel1/escenario/terreno_tiles/camino_horizontal.png",
    ":/recursos/nivel1/escenario/terreno_tiles/camino_oeste_norte.png",
    ":/recursos/nivel1/escenario/terreno_tiles/camino_oeste_sur.png",
    ":/recursos/nivel1/escenario/terreno_tiles/camino_t_abajo.png",
    ":/recursos/nivel1/escenario/terreno_tiles/camino_vertical.png",
    ":/recursos/nivel1/escenario/terreno_tiles/cesped_1.png",
    ":/recursos/nivel1/escenario/terreno_tiles/cesped_2.png",
    ":/recursos/nivel1/escenario/terreno_tiles/piedra_1.png",
    ":/recursos/nivel1/escenario/terreno_tiles/piedra_2.png",
    ":/recursos/nivel1/escenario/terreno_tiles/tierra_1.png",
    ":/recursos/nivel1/escenario/terreno_tiles/tierra_2.png",
    ":/recursos/nivel1/escenario/terreno_tiles/tierra_vegetacion.png",
    ":/recursos/nivel1/escenario/terreno_tiles/vegetacion_densa.png"
};

// Plano del suelo: cada carácter es una celda de 32 x 32 px.
//   v  vegetación densa (bordes de selva)
//   .  césped (dos variantes)
//   g  tierra con vegetación (transiciones)
//   t  tierra (dos variantes)
//   p  piedra (plaza, explanada de la puerta, ruinas; dos variantes)
//   |  camino vertical          -  camino horizontal      +  cruce
//   r  curva este-sur (┌)       7  curva oeste-sur (┐)
//   J  curva oeste-norte (┘)    T  T hacia abajo (┬)
//
// Zonas: puerta arriba al centro, plaza central de piedra, zona izquierda de
// tierra, zona derecha de ruinas, claros inferiores y entrada abajo (col. 15).
const char *const PLANO_TERRENO[Nivel1::FILAS] = {
    "vvvvvvvvvvvvvpppppvvvvvvvvvvvv",
    "vvvvv.vvvvv.gpppppg.vvvvv.vvvv",
    "vvv.....v...gtppptg...v.....vv",
    "vv..g..........|..........g..v",
    "v....r---------+---------7..vv",
    "vv...|.....g...|...g.....|..vv",
    "vvgtttg..gtttttttttttg.gtttgvv",
    "vvtttttt.ttppppppppptt.tppptvv",
    "vvgttttt.tpppppppppppt.tppptvv",
    "vvttttt--tppppppppppp--tppptvv",
    "v.tttttt.tpppppppppppt.tpppt.v",
    "vvgtttg..tpppppppppppt.ttptt.v",
    "vv......gttppppppppptt.gtttgvv",
    "vv..g....gtttttttttttg......vv",
    "v..gtttt.......|..g....ggggvvv",
    "vv.ttttt-------+-------gttg.vv",
    "vv.ttttg....g..|.......gggg..v",
    "vvv.gt....g....|....g......vvv",
    "vvvv.vvv..v....|...v..vv.vvvvv",
    "vvvvvvvvvvvvvv.|.vvvvvvvvvvvvv"
};
}

Nivel1::Nivel1(QGraphicsScene *escena)
    : Nivel(escena),
      robin(nullptr)
{
}

Nivel1::~Nivel1()
{
    // El destructor de Personaje retira el sprite de la escena y lo libera.
    // El ítem del terreno lo libera el destructor de Nivel (vector elementos).
    delete robin;
    robin = nullptr;
}

void Nivel1::inicializar()
{
    limites = QRectF(0.0, 0.0, ANCHO_ESCENA, ALTO_ESCENA);
    escena->setSceneRect(limites);
    escena->setBackgroundBrush(QColor(35, 55, 40));

    // Suelo: texturas -> matriz -> imagen única en la capa de terreno.
    cargarTexturasTerreno();
    construirMatrizTerreno();
    dibujarTerreno();

    // Si una imagen no carga, el constructor de Robin lanza una excepción
    // y no queda ningún objeto a medio crear.
    robin = new Robin();
    robin->establecerPosicion(QPointF(INICIO_X, INICIO_Y));
    robin->agregarAEscena(escena);
    restringirALimites(robin);
}

void Nivel1::actualizar(double dt, const EstadoTeclado &teclas)
{
    if (robin == nullptr)
        return;

    // Teclas opuestas presionadas a la vez se anulan.
    const int ejeX = int(teclas.derecha) - int(teclas.izquierda);
    const int ejeY = int(teclas.abajo) - int(teclas.arriba);

    robin->establecerIntencionMovimiento(ejeX, ejeY);
    robin->actualizar(dt);
    restringirALimites(robin);
}

Robin *Nivel1::obtenerRobin() const
{
    return robin;
}

// ---------------------------------------------------------------------------
// Terreno
// ---------------------------------------------------------------------------

void Nivel1::cargarTexturasTerreno()
{
    static_assert(std::size(RUTAS_TERRENO) == std::size_t(CANTIDAD_TEXTURAS),
                  "RUTAS_TERRENO debe tener una ruta por cada TexturaTerreno");

    for (int i = 0; i < CANTIDAD_TEXTURAS; ++i)
    {
        QPixmap textura(RUTAS_TERRENO[i]);
        if (textura.isNull())
            throw std::runtime_error(std::string("No se pudo cargar el recurso: ") + RUTAS_TERRENO[i]);

        // Seguridad: si algún tile no mide 32 x 32, se ajusta sin suavizado.
        if (textura.width() != TAMANIO_CELDA || textura.height() != TAMANIO_CELDA)
            textura = textura.scaled(TAMANIO_CELDA, TAMANIO_CELDA,
                                     Qt::IgnoreAspectRatio, Qt::FastTransformation);

        texturasTerreno[i] = textura;
    }
}

void Nivel1::construirMatrizTerreno()
{
    // Recorre el plano fila por fila y traduce cada símbolo a un tipo de terreno.
    for (int fila = 0; fila < FILAS; ++fila)
    {
        if (std::strlen(PLANO_TERRENO[fila]) != std::size_t(COLUMNAS))
            throw std::logic_error("El plano del terreno tiene una fila de longitud incorrecta: "
                                   + std::to_string(fila));

        for (int columna = 0; columna < COLUMNAS; ++columna)
            matrizTerreno[fila][columna] = convertirSimbolo(PLANO_TERRENO[fila][columna]);
    }
}

void Nivel1::dibujarTerreno()
{
    // Las 600 celdas se pintan una sola vez sobre un único lienzo.
    // Así la escena maneja un solo ítem de suelo en lugar de 600 y no aparecen
    // líneas entre tiles por redondeos al dibujar.
    QPixmap lienzo(COLUMNAS * TAMANIO_CELDA, FILAS * TAMANIO_CELDA);
    lienzo.fill(Qt::transparent);

    QPainter pintor(&lienzo);
    for (int fila = 0; fila < FILAS; ++fila)
    {
        for (int columna = 0; columna < COLUMNAS; ++columna)
        {
            const TexturaTerreno textura =
                elegirTextura(matrizTerreno[fila][columna], fila, columna);
            pintor.drawPixmap(columna * TAMANIO_CELDA, fila * TAMANIO_CELDA,
                              texturasTerreno[textura]);
        }
    }
    pintor.end();

    QGraphicsPixmapItem *terreno = new QGraphicsPixmapItem(lienzo);
    terreno->setPos(0.0, 0.0);
    terreno->setTransformationMode(Qt::FastTransformation);
    terreno->setZValue(Profundidad::TERRENO);
    agregarElemento(terreno);   // el nivel es dueño del ítem
}

Nivel1::TipoTerreno Nivel1::convertirSimbolo(char simbolo) const
{
    switch (simbolo)
    {
    case '.': return TipoTerreno::Cesped;
    case 'v': return TipoTerreno::VegetacionDensa;
    case 'g': return TipoTerreno::TierraVegetacion;
    case 't': return TipoTerreno::Tierra;
    case 'p': return TipoTerreno::Piedra;
    case '|': return TipoTerreno::CaminoVertical;
    case '-': return TipoTerreno::CaminoHorizontal;
    case '+': return TipoTerreno::CaminoCruce;
    case 'r': return TipoTerreno::CaminoEsteSur;
    case '7': return TipoTerreno::CaminoOesteSur;
    case 'J': return TipoTerreno::CaminoOesteNorte;
    case 'T': return TipoTerreno::CaminoTAbajo;
    default:
        throw std::logic_error(std::string("Símbolo desconocido en el plano del terreno: ") + simbolo);
    }
}

Nivel1::TexturaTerreno Nivel1::elegirTextura(TipoTerreno tipo, int fila, int columna) const
{
    // Valor fijo entre 0 y 99 para cada celda: las variantes se reparten de
    // forma irregular, pero el mapa es idéntico en cada ejecución.
    const int valor = valorDeterminista(fila, columna);

    switch (tipo)
    {
    case TipoTerreno::Cesped:
        return valor < 35 ? TEX_CESPED_2 : TEX_CESPED_1;
    case TipoTerreno::VegetacionDensa:
        return TEX_VEGETACION_DENSA;
    case TipoTerreno::TierraVegetacion:
        return TEX_TIERRA_VEGETACION;
    case TipoTerreno::Tierra:
        return valor < 50 ? TEX_TIERRA_2 : TEX_TIERRA_1;
    case TipoTerreno::Piedra:
        return valor < 40 ? TEX_PIEDRA_2 : TEX_PIEDRA_1;
    case TipoTerreno::CaminoVertical:
        return TEX_CAMINO_VERTICAL;
    case TipoTerreno::CaminoHorizontal:
        return TEX_CAMINO_HORIZONTAL;
    case TipoTerreno::CaminoCruce:
        return TEX_CAMINO_CRUCE;
    case TipoTerreno::CaminoEsteSur:
        return valor < 50 ? TEX_CAMINO_ESTE_SUR_2 : TEX_CAMINO_ESTE_SUR_1;
    case TipoTerreno::CaminoOesteSur:
        return TEX_CAMINO_OESTE_SUR;
    case TipoTerreno::CaminoOesteNorte:
        return TEX_CAMINO_OESTE_NORTE;
    case TipoTerreno::CaminoTAbajo:
        return TEX_CAMINO_T_ABAJO;
    }
    return TEX_CESPED_1;
}

int Nivel1::valorDeterminista(int fila, int columna)
{
    // Hash entero sencillo: mezcla fila y columna con multiplicaciones por
    // números grandes y desplazamientos de bits. Reparte las variantes sin
    // formar bandas visibles y siempre da el mismo resultado para la misma
    // celda (no usa rand() ni la hora).
    unsigned int valor = unsigned(fila) * 374761393u + unsigned(columna) * 668265263u;
    valor = (valor ^ (valor >> 13)) * 1274126177u;
    valor = valor ^ (valor >> 16);
    return int(valor % 100u);
}

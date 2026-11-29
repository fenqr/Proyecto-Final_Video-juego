#ifndef NIVEL1_H
#define NIVEL1_H

#include "nivel.h"

#include <QPixmap>
#include <QString>
#include <array>

class Robin;

// Nivel 1: terrazas sagradas en vista cenital con cámara fija.
class Nivel1 : public Nivel
{
public:
    explicit Nivel1(QGraphicsScene *escena);
    ~Nivel1() override;

    void inicializar() override;
    void actualizar(double dt, const EstadoTeclado &teclas) override;

    Robin *obtenerRobin() const;

    // Dimensiones de la matriz gráfica del suelo.
    static constexpr int FILAS = 20;
    static constexpr int COLUMNAS = 30;
    static constexpr int TAMANIO_CELDA = 32;   // px

private:
    // Qué hay en cada celda del suelo (significado, no imagen concreta).
    enum class TipoTerreno
    {
        Cesped,
        VegetacionDensa,
        TierraVegetacion,
        Tierra,
        Piedra,
        CaminoVertical,
        CaminoHorizontal,
        CaminoCruce,
        CaminoEsteSur,
        CaminoOesteSur,
        CaminoOesteNorte,
        CaminoTAbajo
    };

    // Una entrada por cada imagen de terreno_tiles (mismo orden que las
    // rutas en nivel1.cpp).
    enum TexturaTerreno
    {
        TEX_CAMINO_CRUCE,
        TEX_CAMINO_ESTE_SUR_1,
        TEX_CAMINO_ESTE_SUR_2,
        TEX_CAMINO_HORIZONTAL,
        TEX_CAMINO_OESTE_NORTE,
        TEX_CAMINO_OESTE_SUR,
        TEX_CAMINO_T_ABAJO,
        TEX_CAMINO_VERTICAL,
        TEX_CESPED_1,
        TEX_CESPED_2,
        TEX_PIEDRA_1,
        TEX_PIEDRA_2,
        TEX_TIERRA_1,
        TEX_TIERRA_2,
        TEX_TIERRA_VEGETACION,
        TEX_VEGETACION_DENSA,
        CANTIDAD_TEXTURAS
    };

    // Terreno
    void cargarTexturasTerreno();
    void construirMatrizTerreno();
    void dibujarTerreno();
    TipoTerreno convertirSimbolo(char simbolo) const;
    TexturaTerreno elegirTextura(TipoTerreno tipo, int fila, int columna) const;
    static int valorDeterminista(int fila, int columna);

    Robin *robin;   // propiedad de Nivel1

    // Matriz gráfica del suelo: 20 filas x 30 columnas.
    std::array<std::array<TipoTerreno, COLUMNAS>, FILAS> matrizTerreno;

    // Cada textura se carga una sola vez y se reutiliza en todas las celdas.
    std::array<QPixmap, CANTIDAD_TEXTURAS> texturasTerreno;
};

#endif // NIVEL1_H

#include "robin.h"

#include <QtMath>
#include <algorithm>

namespace
{
// Valores provisionales (pendientes de balance).
constexpr int VIDA_INICIAL = 100;
constexpr double RAPIDEZ_INICIAL = 150.0;      // px/s
constexpr double ENERGIA_MAXIMA = 100.0;

// Apariencia
constexpr double ALTURA_VISIBLE = 64.0;        // altura real de Robin en la escena, px
const Qt::TransformationMode MODO_ESCALADO = Qt::FastTransformation;   // pixel art nítido
constexpr double SEGUNDOS_REPOSO = 0.25;       // sin efecto mientras el reposo sea estático
constexpr double SEGUNDOS_CAMINAR = 0.12;      // por fotograma

const QString CARPETA_REPOSO = ":/recursos/nivel1/robin/reposo";
const QString CARPETA_CAMINAR = ":/recursos/nivel1/robin/caminar";
const QString CARPETA_CAMINAR_ARRIBA = ":/recursos/nivel1/robin/caminar_arriba";
}

Robin::Robin()
    : Personaje(VIDA_INICIAL, RAPIDEZ_INICIAL),
      ejeX(0),
      ejeY(0),
      orientacion(Direccion::Abajo),
      energia(ENERGIA_MAXIMA),
      energiaMaxima(ENERGIA_MAXIMA)
{
    cargarAnimaciones();
    reproducirAnimacion(&reposoAbajo, false);
}

void Robin::cargarAnimaciones()
{
    // Fotogramas identificados en las hojas numeradas:
    //   reposo  f01_c01 : de frente            (un solo fotograma estático)
    //   reposo  f02_c01 : de espaldas          (un solo fotograma estático)
    //   reposo  f03_c01 : perfil hacia la derecha (estático; reflejado = izquierda)
    //   caminar f01_c01-c04 : de frente
    //   caminar f03_c01-c04 : perfil hacia la derecha
    //   caminar_arriba f01_c01-c04 : de espaldas
    // El reposo usa un único fotograma para evitar el temblor entre poses.
    // Al tener un solo fotograma, avanzarAnimacion() no vuelve a tocar el sprite.
    reposoAbajo  = cargarAnimacion(rutasDeFila(CARPETA_REPOSO, 1, 1, 1),
                                   ALTURA_VISIBLE, SEGUNDOS_REPOSO, MODO_ESCALADO);
    reposoArriba = cargarAnimacion(rutasDeFila(CARPETA_REPOSO, 2, 1, 1),
                                   ALTURA_VISIBLE, SEGUNDOS_REPOSO, MODO_ESCALADO);
    reposoLado   = cargarAnimacion(rutasDeFila(CARPETA_REPOSO, 3, 1, 1),
                                   ALTURA_VISIBLE, SEGUNDOS_REPOSO, MODO_ESCALADO);
    caminarAbajo = cargarAnimacion(rutasDeFila(CARPETA_CAMINAR, 1, 1, 4),
                                   ALTURA_VISIBLE, SEGUNDOS_CAMINAR, MODO_ESCALADO);
    caminarLado  = cargarAnimacion(rutasDeFila(CARPETA_CAMINAR, 3, 1, 4),
                                   ALTURA_VISIBLE, SEGUNDOS_CAMINAR, MODO_ESCALADO);
    caminarArriba = cargarAnimacion(rutasDeFila(CARPETA_CAMINAR_ARRIBA, 1, 1, 4),
                                    ALTURA_VISIBLE, SEGUNDOS_CAMINAR, MODO_ESCALADO);

    // Tamaño lógico: la caja que contiene cualquier fotograma. Así el control
    // de límites no cambia de fotograma a fotograma.
    double ancho = 0.0;
    double alto = 0.0;
    const Animacion *todas[] = {&reposoAbajo, &reposoArriba, &reposoLado,
                                &caminarAbajo, &caminarLado, &caminarArriba};
    for (const Animacion *animacion : todas)
    {
        ancho = std::max(ancho, animacion->tamanioMaximo.width());
        alto = std::max(alto, animacion->tamanioMaximo.height());
    }
    establecerTamanio(QSizeF(ancho, alto));
}

void Robin::establecerIntencionMovimiento(int nuevoEjeX, int nuevoEjeY)
{
    // Se limita cada eje a -1, 0 o 1.
    ejeX = (nuevoEjeX > 0) - (nuevoEjeX < 0);
    ejeY = (nuevoEjeY > 0) - (nuevoEjeY < 0);

    calcularVelocidad();
    actualizarOrientacion();
}

void Robin::detener()
{
    ejeX = 0;
    ejeY = 0;
    velocidad = QPointF(0.0, 0.0);
}

void Robin::actualizar(double dt)
{
    desplazar(dt);
    seleccionarAnimacion();
    avanzarAnimacion(dt);
    sincronizarSprite();
}

Direccion Robin::obtenerOrientacion() const
{
    return orientacion;
}

bool Robin::estaEnMovimiento() const
{
    return ejeX != 0 || ejeY != 0;
}

double Robin::obtenerEnergia() const
{
    return energia;
}

double Robin::obtenerEnergiaMaxima() const
{
    return energiaMaxima;
}

void Robin::calcularVelocidad()
{
    if (ejeX == 0 && ejeY == 0)
    {
        velocidad = QPointF(0.0, 0.0);
        return;
    }

    // Normalización: en diagonal la rapidez sigue siendo 150 px/s.
    const double longitud = qSqrt(double(ejeX * ejeX + ejeY * ejeY));
    velocidad = QPointF(ejeX / longitud, ejeY / longitud) * rapidez;
}

void Robin::actualizarOrientacion()
{
    // Si está quieta conserva la última orientación.
    // En diagonal prevalece la dirección horizontal.
    if (ejeX > 0)
        orientacion = Direccion::Derecha;
    else if (ejeX < 0)
        orientacion = Direccion::Izquierda;
    else if (ejeY > 0)
        orientacion = Direccion::Abajo;
    else if (ejeY < 0)
        orientacion = Direccion::Arriba;
}

void Robin::seleccionarAnimacion()
{
    const bool enMovimiento = estaEnMovimiento();

    switch (orientacion)
    {
    case Direccion::Abajo:
        reproducirAnimacion(enMovimiento ? &caminarAbajo : &reposoAbajo, false);
        break;

    case Direccion::Arriba:
        reproducirAnimacion(enMovimiento ? &caminarArriba : &reposoArriba, false);
        break;

    case Direccion::Derecha:
        reproducirAnimacion(enMovimiento ? &caminarLado : &reposoLado, false);
        break;

    case Direccion::Izquierda:
        reproducirAnimacion(enMovimiento ? &caminarLado : &reposoLado, true);
        break;
    }
}

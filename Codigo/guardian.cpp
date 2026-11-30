#include "guardian.h"

#include <QLineF>
#include <QRandomGenerator>
#include <QtMath>
#include <algorithm>

namespace
{
// Apariencia
constexpr double ALTURA_VISIBLE = 84.0;   // el guardián es más alto que Robin (64 px)
const Qt::TransformationMode MODO_ESCALADO = Qt::FastTransformation;
constexpr double SEGUNDOS_CAMINAR = 0.14;
constexpr double SEGUNDOS_ATAQUE = 0.10;
constexpr double SEGUNDOS_HERIDO = 0.10;
constexpr double SEGUNDOS_DERROTA = 0.16;
constexpr int FOTOGRAMA_IMPACTO = 3;      // en el 4.º fotograma el puño toca el suelo

// Comportamiento
constexpr double AMPLITUD_PATRULLA = 70.0;      // px (movimiento armónico)
constexpr double FRECUENCIA_PATRULLA = 0.9;     // rad/s
constexpr double RADIO_TERRITORIO = 420.0;      // no persigue más allá
constexpr double DURACION_ESQUIVA = 0.30;       // s
constexpr double FACTOR_ESQUIVA = 3.0;          // veces su rapidez
constexpr double DURACION_HERIDO = 0.35;        // s
constexpr double CONTRAATAQUE = 0.30;           // s de enfriamiento al contraatacar
constexpr double FACTOR_NO_PREPARADO = 0.35;    // esquiva reducida ante lo inesperado
constexpr int ATAQUES_MINIMOS_PARA_APRENDER = 3;

const QString CARPETA_CAMINAR = ":/recursos/nivel1/guardian/caminar";
const QString CARPETA_ATAQUE = ":/recursos/nivel1/guardian/ataque";
const QString CARPETA_DANIO = ":/recursos/nivel1/guardian/danio_derrota";

QPointF normalizar(const QPointF &vector)
{
    const double longitud = qSqrt(vector.x() * vector.x() + vector.y() * vector.y());
    return longitud < 1e-6 ? QPointF(0, 0) : vector / longitud;
}
}

Guardian::Guardian(const ConfiguracionGuardian &configuracion, Dificultad dificultad)
    : Personaje(configuracion.vida, configuracion.rapidez),
      configuracion(configuracion),
      dificultad(dificultad),
      estado(EstadoGuardian::Patrullar),
      tiempoEstado(0.0),
      enfriamientoAtaque(0.0),
      golpeAplicado(false),
      tiempoDesvio(0.0),
      tiempoPatrulla(0.0),
      orientacion(0, 1)
{
    tamanioPies = QSizeF(34.0, 12.0);   // base más ancha que la de Robin
    cargarAnimaciones();
    reproducirAnimacion(&caminarAbajo, false);
}

// ---------------------------------------------------------------------------
// Dificultad: tabla acordada para el guardián del nivel 1 y valores del
// guardián final (nivel 2). No cambian durante la partida.
// ---------------------------------------------------------------------------

ConfiguracionGuardian Guardian::configuracionNivel1(Dificultad dificultad)
{
    //        vida daño esquiva intervalo rapidez detección rango de ataque
    switch (dificultad)
    {
    case Dificultad::Facil:   return {60, 6, 0.20, 2.5, 65.0, 200.0, 58.0};
    case Dificultad::Normal:  return {100, 12, 0.45, 1.8, 100.0, 280.0, 58.0};
    case Dificultad::Dificil: return {150, 18, 0.70, 1.2, 135.0, 350.0, 58.0};
    }
    return {100, 12, 0.45, 1.8, 100.0, 280.0, 58.0};
}

ConfiguracionGuardian Guardian::configuracionFinal(Dificultad dificultad)
{
    switch (dificultad)
    {
    case Dificultad::Facil:   return {100, 10, 0.20, 2.5, 70.0, 260.0, 64.0};
    case Dificultad::Normal:  return {150, 15, 0.45, 1.8, 85.0, 300.0, 64.0};
    case Dificultad::Dificil: return {200, 20, 0.70, 1.2, 100.0, 340.0, 64.0};
    }
    return {150, 15, 0.45, 1.8, 85.0, 300.0, 64.0};
}

void Guardian::cargarAnimaciones()
{
    caminarAbajo = cargarAnimacion(rutasDeFila(CARPETA_CAMINAR, 1, 1, 3),
                                   ALTURA_VISIBLE, SEGUNDOS_CAMINAR, MODO_ESCALADO);
    caminarArriba = cargarAnimacion(rutasDeFila(CARPETA_CAMINAR, 2, 1, 4),
                                    ALTURA_VISIBLE, SEGUNDOS_CAMINAR, MODO_ESCALADO);
    caminarIzquierda = cargarAnimacion(rutasDeFila(CARPETA_CAMINAR, 3, 1, 4),
                                       ALTURA_VISIBLE, SEGUNDOS_CAMINAR, MODO_ESCALADO);
    caminarDerecha = cargarAnimacion(rutasDeFila(CARPETA_CAMINAR, 4, 1, 4),
                                     ALTURA_VISIBLE, SEGUNDOS_CAMINAR, MODO_ESCALADO);

    ataqueAbajo = cargarAnimacion(rutasDeFila(CARPETA_ATAQUE, 1, 1, 6),
                                  ALTURA_VISIBLE, SEGUNDOS_ATAQUE, MODO_ESCALADO);
    ataqueArriba = cargarAnimacion(rutasDeFila(CARPETA_ATAQUE, 2, 1, 6),
                                   ALTURA_VISIBLE, SEGUNDOS_ATAQUE, MODO_ESCALADO);
    ataqueIzquierda = cargarAnimacion(rutasDeFila(CARPETA_ATAQUE, 3, 1, 6),
                                      ALTURA_VISIBLE, SEGUNDOS_ATAQUE, MODO_ESCALADO);
    ataqueDerecha = cargarAnimacion(rutasDeFila(CARPETA_ATAQUE, 4, 1, 6),
                                    ALTURA_VISIBLE, SEGUNDOS_ATAQUE, MODO_ESCALADO);

    // danio_derrota: f01 golpe recibido, f02 derrumbe hasta quedar en piedras.
    herido = cargarAnimacion(rutasDeFila(CARPETA_DANIO, 1, 1, 3),
                             ALTURA_VISIBLE, SEGUNDOS_HERIDO, MODO_ESCALADO);
    derrota = cargarAnimacion(rutasDeFila(CARPETA_DANIO, 2, 1, 6),
                              ALTURA_VISIBLE, SEGUNDOS_DERROTA, MODO_ESCALADO);

    double ancho = 0.0;
    double alto = 0.0;
    const Animacion *movimiento[] = {&caminarAbajo, &caminarArriba,
                                     &caminarIzquierda, &caminarDerecha};
    for (const Animacion *animacion : movimiento)
    {
        ancho = std::max(ancho, animacion->tamanioMaximo.width());
        alto = std::max(alto, animacion->tamanioMaximo.height());
    }
    establecerTamanio(QSizeF(ancho, alto));
}

void Guardian::establecerPuntoInicial(const QPointF &punto)
{
    puntoInicial = punto;
    establecerPosicion(punto);
}

void Guardian::restablecer()
{
    vida = vidaMaxima;
    velocidad = QPointF(0, 0);
    enfriamientoAtaque = configuracion.intervaloAtaque;
    tiempoPatrulla = 0.0;
    cambiarEstado(EstadoGuardian::Patrullar);
    establecerPosicion(puntoInicial);
}

// ===========================================================================
// 1. Percepción: qué siente el guardián en este instante.
// ===========================================================================

void Guardian::percibir(const QPointF &posicionRobin, bool robinVulnerable)
{
    const QPointF diferencia = posicionRobin - posicion;
    percepcion.distancia = QLineF(posicion, posicionRobin).length();
    percepcion.direccionARobin = normalizar(diferencia);
    percepcion.robinDetectada = percepcion.distancia <= configuracion.rangoDeteccion;
    percepcion.robinEnRangoAtaque = percepcion.distancia <= configuracion.rangoAtaque;
    percepcion.robinVulnerable = robinVulnerable;
}

// ===========================================================================
// 2. Razonamiento: elige la mejor acción según lo percibido.
// ===========================================================================

void Guardian::razonar()
{
    // Acciones en curso que no se interrumpen.
    if (estado == EstadoGuardian::Derrotado || estado == EstadoGuardian::Atacar
        || estado == EstadoGuardian::Esquivar || estado == EstadoGuardian::Herido)
        return;

    const double distanciaAlInicio = QLineF(posicion, puntoInicial).length();

    // Demasiado lejos de su territorio: regresa aunque vea a Robin.
    if (distanciaAlInicio > RADIO_TERRITORIO)
    {
        cambiarEstado(EstadoGuardian::Regresar);
        return;
    }

    if (percepcion.robinDetectada)
    {
        if (percepcion.robinEnRangoAtaque && percepcion.robinVulnerable
            && enfriamientoAtaque <= 0.0)
        {
            cambiarEstado(EstadoGuardian::Atacar);
            golpeAplicado = false;
        }
        else if (estado != EstadoGuardian::Perseguir)
        {
            cambiarEstado(EstadoGuardian::Perseguir);
        }
        return;
    }

    // Sin Robin a la vista: vuelve a su puesto y patrulla.
    if (estado == EstadoGuardian::Perseguir || estado == EstadoGuardian::Regresar)
    {
        if (distanciaAlInicio > 6.0)
        {
            if (estado != EstadoGuardian::Regresar)
                cambiarEstado(EstadoGuardian::Regresar);
            return;
        }
        tiempoPatrulla = 0.0;
        cambiarEstado(EstadoGuardian::Patrullar);
    }
}

// ===========================================================================
// 3. Acción: ejecuta la decisión (movimiento, ataque, esquiva).
// ===========================================================================

void Guardian::actuar(double dt)
{
    enfriamientoAtaque = std::max(0.0, enfriamientoAtaque - dt);
    tiempoDesvio = std::max(0.0, tiempoDesvio - dt);
    tiempoEstado += dt;

    switch (estado)
    {
    case EstadoGuardian::Patrullar:
    {
        // Vaivén horizontal con movimiento armónico: x = x0 + A·sen(ωt),
        // velocidad = A·ω·cos(ωt).
        tiempoPatrulla += dt;
        velocidad = QPointF(AMPLITUD_PATRULLA * FRECUENCIA_PATRULLA
                                * qCos(FRECUENCIA_PATRULLA * tiempoPatrulla),
                            0.0);
        if (qAbs(velocidad.x()) > 1.0)
            orientacion = QPointF(velocidad.x() > 0 ? 1.0 : -1.0, 0.0);
        break;
    }

    case EstadoGuardian::Perseguir:
        if (percepcion.robinEnRangoAtaque)
        {
            velocidad = QPointF(0, 0);   // espera su turno de atacar
            orientacion = percepcion.direccionARobin;
        }
        else
        {
            // Si un obstáculo lo frenó, sigue el desvío elegido por el nivel.
            moverHacia(tiempoDesvio > 0.0 ? direccionDesvio : percepcion.direccionARobin, 1.0);
        }
        break;

    case EstadoGuardian::Regresar:
        moverHacia(tiempoDesvio > 0.0 ? direccionDesvio : normalizar(puntoInicial - posicion), 0.9);
        break;

    case EstadoGuardian::Atacar:
        velocidad = QPointF(0, 0);
        orientacion = percepcion.direccionARobin;
        if (tiempoEstado >= duracion(ataqueAbajo))
        {
            enfriamientoAtaque = configuracion.intervaloAtaque;
            cambiarEstado(EstadoGuardian::Perseguir);
        }
        break;

    case EstadoGuardian::Esquivar:
        velocidad = direccionEsquiva * rapidez * FACTOR_ESQUIVA;
        if (tiempoEstado >= DURACION_ESQUIVA)
            cambiarEstado(EstadoGuardian::Perseguir);
        break;

    case EstadoGuardian::Herido:
        velocidad = QPointF(0, 0);
        if (tiempoEstado >= DURACION_HERIDO)
            cambiarEstado(EstadoGuardian::Perseguir);
        break;

    case EstadoGuardian::Derrotado:
        velocidad = QPointF(0, 0);
        break;
    }
}

void Guardian::actualizar(double dt)
{
    actuar(dt);
    desplazar(dt);
    seleccionarAnimacion();

    // Quieto (esperando) no avanza el ciclo de pasos; la derrota se queda
    // en su último fotograma (montón de piedras).
    const bool quieto = estado == EstadoGuardian::Perseguir
                        && velocidad.x() == 0.0 && velocidad.y() == 0.0;
    const bool derrotaTerminada = estado == EstadoGuardian::Derrotado
                                  && tiempoEstado >= duracion(derrota) - derrota.segundosPorFotograma;
    if (!quieto && !derrotaTerminada)
        avanzarAnimacion(dt);

    sincronizarSprite();
}

bool Guardian::golpeEnEsteMomento()
{
    if (estado != EstadoGuardian::Atacar || golpeAplicado)
        return false;

    if (tiempoEstado >= FOTOGRAMA_IMPACTO * SEGUNDOS_ATAQUE)
    {
        golpeAplicado = true;
        return true;
    }
    return false;
}

bool Guardian::recibirAtaque(TipoAtaque tipo, int danio)
{
    if (estado == EstadoGuardian::Derrotado)
        return false;

    // Decide si esquiva según lo que ha aprendido de Robin.
    const bool esquiva = QRandomGenerator::global()->generateDouble() < probabilidadEsquivar(tipo);
    aprender(tipo, esquiva);

    if (esquiva)
    {
        // Salto lateral, perpendicular a la dirección de Robin.
        const QPointF perpendicular(-percepcion.direccionARobin.y(),
                                    percepcion.direccionARobin.x());
        direccionEsquiva = QRandomGenerator::global()->bounded(2) == 0 ? perpendicular
                                                                       : -perpendicular;
        cambiarEstado(EstadoGuardian::Esquivar);
        return false;
    }

    recibirDanio(danio);
    if (!estaVivo())
    {
        // El montón de piedras ocupa más suelo que sus pies: colisión más ancha.
        tamanioPies = QSizeF(56.0, 18.0);
        velocidad = QPointF(0, 0);
        cambiarEstado(EstadoGuardian::Derrotado);
        return true;
    }

    cambiarEstado(EstadoGuardian::Herido);

    // Si Robin abusa del ataque básico, el guardián aprende a contraatacar.
    if (tipo == TipoAtaque::Normal && predominanNormales())
        enfriamientoAtaque = std::min(enfriamientoAtaque, CONTRAATAQUE);

    return true;
}

// ===========================================================================
// 4. Aprendizaje: registro de interacciones y su uso en decisiones futuras.
// ===========================================================================

void Guardian::aprender(TipoAtaque tipo, bool esquivado)
{
    if (tipo == TipoAtaque::Normal)
    {
        ++historial.ataquesNormalesRecibidos;
        if (esquivado)
            ++historial.esquivasNormales;
    }
    else
    {
        ++historial.ataquesEspecialesRecibidos;
        if (esquivado)
            ++historial.esquivasEspeciales;
    }
}

bool Guardian::predominanEspeciales() const
{
    const int total = historial.ataquesNormalesRecibidos + historial.ataquesEspecialesRecibidos;
    return total >= ATAQUES_MINIMOS_PARA_APRENDER
           && historial.ataquesEspecialesRecibidos > historial.ataquesNormalesRecibidos;
}

bool Guardian::predominanNormales() const
{
    const int total = historial.ataquesNormalesRecibidos + historial.ataquesEspecialesRecibidos;
    return total >= ATAQUES_MINIMOS_PARA_APRENDER
           && historial.ataquesNormalesRecibidos > historial.ataquesEspecialesRecibidos;
}

double Guardian::probabilidadEsquivar(TipoAtaque tipo) const
{
    // La probabilidad base de la dificultad no cambia. Lo aprendido decide
    // ante qué tipo de ataque está preparado: frente al ataque que Robin usa
    // con más frecuencia esquiva con la probabilidad completa; frente al
    // inesperado, solo con una fracción.
    const bool preparado = (tipo == TipoAtaque::Especial && predominanEspeciales())
                           || (tipo == TipoAtaque::Normal && predominanNormales());
    return preparado ? configuracion.probabilidadEsquiva
                     : configuracion.probabilidadEsquiva * FACTOR_NO_PREPARADO;
}

QString Guardian::describirAprendizaje() const
{
    QString preparado = "nada en particular";
    if (predominanEspeciales())
        preparado = "la Hana Hana no Mi";
    else if (predominanNormales())
        preparado = "los ataques directos";

    return QString("Ataques recibidos: %1 directos, %2 Hana Hana. Esquivas: %3. "
                   "Está preparado para %4.")
        .arg(historial.ataquesNormalesRecibidos)
        .arg(historial.ataquesEspecialesRecibidos)
        .arg(historial.esquivasNormales + historial.esquivasEspeciales)
        .arg(preparado);
}

// ---------------------------------------------------------------------------

Dificultad Guardian::obtenerDificultad() const
{
    return dificultad;
}

void Guardian::establecerDesvio(const QPointF &direccion, double segundos)
{
    direccionDesvio = normalizar(direccion);
    tiempoDesvio = segundos;
}

bool Guardian::estaDesviandose() const
{
    return tiempoDesvio > 0.0;
}

void Guardian::registrarGolpeAcertado()
{
    ++historial.golpesAcertados;
}

int Guardian::obtenerDanio() const
{
    return configuracion.danio;
}

double Guardian::obtenerRangoAtaque() const
{
    return configuracion.rangoAtaque;
}

EstadoGuardian Guardian::obtenerEstado() const
{
    return estado;
}

bool Guardian::estaDerrotado() const
{
    return estado == EstadoGuardian::Derrotado;
}

const HistorialGuardian &Guardian::obtenerHistorial() const
{
    return historial;
}

void Guardian::cambiarEstado(EstadoGuardian nuevo)
{
    estado = nuevo;
    tiempoEstado = 0.0;
}

void Guardian::moverHacia(const QPointF &direccion, double factorRapidez)
{
    velocidad = direccion * rapidez * factorRapidez;
    if (direccion != QPointF(0, 0))
        orientacion = direccion;
}

double Guardian::duracion(const Animacion &animacion) const
{
    return animacion.segundosPorFotograma * double(animacion.fotogramas.size());
}

void Guardian::seleccionarAnimacion()
{
    if (estado == EstadoGuardian::Derrotado)
    {
        reproducirAnimacion(&derrota, false);
        return;
    }
    if (estado == EstadoGuardian::Herido)
    {
        reproducirAnimacion(&herido, false);
        return;
    }

    // Dirección dominante de la orientación.
    const bool horizontal = qAbs(orientacion.x()) > qAbs(orientacion.y());
    const bool atacando = estado == EstadoGuardian::Atacar;

    if (horizontal && orientacion.x() > 0)
        reproducirAnimacion(atacando ? &ataqueDerecha : &caminarDerecha, false);
    else if (horizontal)
        reproducirAnimacion(atacando ? &ataqueIzquierda : &caminarIzquierda, false);
    else if (orientacion.y() < 0)
        reproducirAnimacion(atacando ? &ataqueArriba : &caminarArriba, false);
    else
        reproducirAnimacion(atacando ? &ataqueAbajo : &caminarAbajo, false);
}

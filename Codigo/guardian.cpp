#include "guardian.h"

#include <QLineF>
#include <QRandomGenerator>
#include <QtMath>
#include <algorithm>

namespace
{
constexpr double ALTURA_VISIBLE = 84.0;
const Qt::TransformationMode MODO_ESCALADO = Qt::FastTransformation;
constexpr double SEGUNDOS_CAMINAR = 0.14;
constexpr double SEGUNDOS_ATAQUE = 0.10;
constexpr double SEGUNDOS_HERIDO = 0.10;
constexpr double SEGUNDOS_DERROTA = 0.16;
constexpr int FOTOGRAMA_IMPACTO = 3;

constexpr double AMPLITUD_PATRULLA = 70.0;
constexpr double FRECUENCIA_PATRULLA = 0.9;
constexpr double RADIO_TERRITORIO = 420.0;
constexpr double DURACION_ESQUIVA = 0.30;
constexpr double FACTOR_ESQUIVA = 3.0;
constexpr double DURACION_HERIDO = 0.35;
constexpr double CONTRAATAQUE = 0.30;
constexpr double FACTOR_NO_PREPARADO = 0.35;
constexpr int ATAQUES_MINIMOS_PARA_APRENDER = 3;

const QString CARPETA_CAMINAR = ":/recursos/nivel1/guardian/caminar";
const QString CARPETA_ATAQUE = ":/recursos/nivel1/guardian/ataque";
const QString CARPETA_DANIO = ":/recursos/nivel1/guardian/danio_derrota";

const QString CARPETA_MOVIMIENTO_LATERAL = ":/recursos/nivel2/guardian/movimiento";
const QString CARPETA_ATAQUE_LATERAL = ":/recursos/nivel2/guardian/ataque";
const QString CARPETA_DANIO_LATERAL = ":/recursos/nivel2/guardian/danio_derrota";
constexpr double ALTURA_LATERAL = 100.0;
constexpr double ALTURA_PNG_REPOSO_LATERAL = 343.0;
constexpr int FOTOGRAMA_IMPACTO_LATERAL = 2;
constexpr double SEGUNDOS_REPOSO_LATERAL = 0.16;
constexpr double DISTANCIA_ESQUIVA_LATERAL = 1.0;
constexpr double PROPORCION_ESPECIALES = 0.60;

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
      orientacion(0, 1),
      modoLateral(false),
      arenaMinima(0.0),
      arenaMaxima(0.0)
{
    tamanioPies = QSizeF(34.0, 12.0);
    cargarAnimaciones();
    reproducirAnimacion(&caminarAbajo, false);
}

ConfiguracionGuardian Guardian::configuracionNivel1(Dificultad dificultad)
{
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
    const ParametrosDificultad parametros = parametrosDificultad(dificultad);
    double rapidezGuardian = 85.0;
    if (dificultad == Dificultad::Facil)
        rapidezGuardian = 70.0;
    else if (dificultad == Dificultad::Dificil)
        rapidezGuardian = 100.0;

    return {parametros.vidaGuardian, parametros.danioGuardian, parametros.esquivaGuardian,
            parametros.intervaloAtaqueGuardian, rapidezGuardian, 420.0, 70.0};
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

void Guardian::percibir(const QPointF &posicionRobin, bool robinVulnerable)
{
    const QPointF diferencia = posicionRobin - posicion;
    percepcion.distancia = QLineF(posicion, posicionRobin).length();
    percepcion.direccionARobin = normalizar(diferencia);
    percepcion.robinDetectada = percepcion.distancia <= configuracion.rangoDeteccion;
    percepcion.robinEnRangoAtaque = percepcion.distancia <= configuracion.rangoAtaque;
    percepcion.robinVulnerable = robinVulnerable;
}

void Guardian::razonar()
{
    if (estado == EstadoGuardian::Derrotado || estado == EstadoGuardian::Atacar
        || estado == EstadoGuardian::Esquivar || estado == EstadoGuardian::Herido)
        return;

    const double distanciaAlInicio = QLineF(posicion, puntoInicial).length();

    if (!modoLateral && distanciaAlInicio > RADIO_TERRITORIO)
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

void Guardian::actuar(double dt)
{
    enfriamientoAtaque = std::max(0.0, enfriamientoAtaque - dt);
    tiempoDesvio = std::max(0.0, tiempoDesvio - dt);
    tiempoEstado += dt;

    switch (estado)
    {
    case EstadoGuardian::Patrullar:
    {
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
            velocidad = QPointF(0, 0);
            orientacion = percepcion.direccionARobin;
        }
        else if (modoLateral)
        {
            moverHacia(QPointF(percepcion.direccionARobin.x() >= 0.0 ? 1.0 : -1.0, 0.0), 1.0);
        }
        else
        {
            moverHacia(tiempoDesvio > 0.0 ? direccionDesvio : percepcion.direccionARobin, 1.0);
        }
        break;

    case EstadoGuardian::Regresar:
        if (modoLateral)
            moverHacia(QPointF(puntoInicial.x() >= posicion.x() ? 1.0 : -1.0, 0.0), 0.9);
        else
            moverHacia(tiempoDesvio > 0.0 ? direccionDesvio : normalizar(puntoInicial - posicion), 0.9);
        break;

    case EstadoGuardian::Atacar:
        velocidad = QPointF(0, 0);
        orientacion = percepcion.direccionARobin;
        if (tiempoEstado >= duracion(modoLateral ? ataqueLateral : ataqueAbajo))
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
    if (modoLateral)
        velocidad.setY(0.0);
    desplazar(dt);
    if (modoLateral)
        posicion.setX(qBound(arenaMinima, posicion.x(), arenaMaxima));
    seleccionarAnimacion();

    const bool quieto = estado == EstadoGuardian::Perseguir
                        && velocidad.x() == 0.0 && velocidad.y() == 0.0;
    const Animacion &animacionDerrota = modoLateral ? derrotaLateral : derrota;
    const bool derrotaTerminada = estado == EstadoGuardian::Derrotado
                                  && tiempoEstado >= duracion(animacionDerrota)
                                                         - animacionDerrota.segundosPorFotograma;
    if (!quieto && !derrotaTerminada)
        avanzarAnimacion(dt);

    sincronizarSprite();
}

bool Guardian::golpeEnEsteMomento()
{
    if (estado != EstadoGuardian::Atacar || golpeAplicado)
        return false;

    const int fotogramaImpacto = modoLateral ? FOTOGRAMA_IMPACTO_LATERAL : FOTOGRAMA_IMPACTO;
    if (tiempoEstado >= fotogramaImpacto * SEGUNDOS_ATAQUE)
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

    const bool esquiva = QRandomGenerator::global()->generateDouble() < probabilidadEsquivar(tipo);
    aprender(tipo, esquiva);

    if (esquiva)
    {
        if (modoLateral)
        {
            direccionEsquiva = QPointF(percepcion.direccionARobin.x() >= 0.0
                                           ? -DISTANCIA_ESQUIVA_LATERAL
                                           : DISTANCIA_ESQUIVA_LATERAL,
                                       0.0);

            if (obtenerPrioridad() == Prioridad::Contraataque)
                enfriamientoAtaque = std::min(enfriamientoAtaque, CONTRAATAQUE);
        }
        else
        {
            const QPointF perpendicular(-percepcion.direccionARobin.y(),
                                        percepcion.direccionARobin.x());
            direccionEsquiva = QRandomGenerator::global()->bounded(2) == 0 ? perpendicular
                                                                           : -perpendicular;
        }
        cambiarEstado(EstadoGuardian::Esquivar);
        return false;
    }

    recibirDanio(danio);
    if (!estaVivo())
    {
        tamanioPies = QSizeF(56.0, 18.0);
        velocidad = QPointF(0, 0);
        cambiarEstado(EstadoGuardian::Derrotado);
        return true;
    }

    cambiarEstado(EstadoGuardian::Herido);

    if (modoLateral)
    {
        if (obtenerPrioridad() == Prioridad::Contraataque)
            enfriamientoAtaque = std::min(enfriamientoAtaque, CONTRAATAQUE);
    }

    else if (tipo == TipoAtaque::Normal && predominanNormales())
        enfriamientoAtaque = std::min(enfriamientoAtaque, CONTRAATAQUE);

    return true;
}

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
    if (modoLateral)
        return configuracion.probabilidadEsquiva;

    const bool preparado = (tipo == TipoAtaque::Especial && predominanEspeciales())
                           || (tipo == TipoAtaque::Normal && predominanNormales());
    return preparado ? configuracion.probabilidadEsquiva
                     : configuracion.probabilidadEsquiva * FACTOR_NO_PREPARADO;
}

Guardian::Prioridad Guardian::obtenerPrioridad() const
{
    const int total = historial.ataquesNormalesRecibidos + historial.ataquesEspecialesRecibidos;
    if (total > 0 && historial.ataquesEspecialesRecibidos >= PROPORCION_ESPECIALES * total)
        return Prioridad::Esquiva;
    return Prioridad::Contraataque;
}

void Guardian::establecerHistorial(const HistorialGuardian &historialPrevio)
{
    historial = historialPrevio;
}

QString Guardian::describirAprendizaje() const
{
    if (modoLateral)
    {
        return QString("Recuerda %1 ataques directos y %2 Hana Hana: prioriza %3.")
            .arg(historial.ataquesNormalesRecibidos)
            .arg(historial.ataquesEspecialesRecibidos)
            .arg(obtenerPrioridad() == Prioridad::Esquiva ? "esquivar" : "contraatacar");
    }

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
    if (modoLateral)
    {
        seleccionarAnimacionLateral();
        return;
    }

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

void Guardian::activarModoLateral(double xMinimo, double xMaximo)
{
    const double factor = ALTURA_LATERAL / ALTURA_PNG_REPOSO_LATERAL;
    reposoLateral = cargarAnimacionEscalada(rutasDeFila(CARPETA_MOVIMIENTO_LATERAL, 1, 1, 6),
                                            factor, SEGUNDOS_REPOSO_LATERAL, MODO_ESCALADO, false);
    caminarLateral = cargarAnimacionEscalada(rutasDeFila(CARPETA_MOVIMIENTO_LATERAL, 2, 1, 6),
                                             factor, SEGUNDOS_CAMINAR, MODO_ESCALADO, false);
    ataqueLateral = cargarAnimacionEscalada(rutasDeFila(CARPETA_ATAQUE_LATERAL, 1, 1, 6),
                                            factor, SEGUNDOS_ATAQUE, MODO_ESCALADO, false);

    heridoLateral = cargarAnimacionEscalada(rutasDeFila(CARPETA_DANIO_LATERAL, 1, 3, 5),
                                            factor, SEGUNDOS_HERIDO, MODO_ESCALADO, false);

    std::vector<QString> rutasDerrota = rutasDeFila(CARPETA_DANIO_LATERAL, 2, 1, 6);
    std::reverse(rutasDerrota.begin(), rutasDerrota.end());
    derrotaLateral = cargarAnimacionEscalada(rutasDerrota, factor, SEGUNDOS_DERROTA,
                                             MODO_ESCALADO, false);

    modoLateral = true;
    arenaMinima = std::min(xMinimo, xMaximo);
    arenaMaxima = std::max(xMinimo, xMaximo);
    orientacion = QPointF(-1.0, 0.0);
    tamanioPies = QSizeF(40.0, 12.0);

    QSizeF tamanioMaximo = reposoLateral.tamanioMaximo;
    tamanioMaximo = tamanioMaximo.expandedTo(caminarLateral.tamanioMaximo);
    establecerTamanio(tamanioMaximo);
    seleccionarAnimacion();
}

void Guardian::seleccionarAnimacionLateral()
{
    const bool derecha = orientacion.x() > 0.0;

    switch (estado)
    {
    case EstadoGuardian::Derrotado:
        reproducirAnimacion(&derrotaLateral, false);
        return;
    case EstadoGuardian::Herido:
        reproducirAnimacion(&heridoLateral, derecha);
        return;
    case EstadoGuardian::Atacar:
        reproducirAnimacion(&ataqueLateral, derecha);
        return;
    default:
        break;
    }

    const bool enMovimiento = qAbs(velocidad.x()) > 1.0;
    reproducirAnimacion(enMovimiento ? &caminarLateral : &reposoLateral,
                        enMovimiento && derecha);
}

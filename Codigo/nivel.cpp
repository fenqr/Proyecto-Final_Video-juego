#include "nivel.h"
#include "personaje.h"

#include <QBrush>
#include <QColor>
#include <QDir>
#include <QFile>
#include <QGraphicsTextItem>
#include <QGraphicsSimpleTextItem>
#include <QFont>
#include <QGraphicsItem>
#include <QGraphicsPathItem>
#include <QGraphicsPixmapItem>
#include <QGraphicsRectItem>
#include <QGraphicsScene>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPainter>
#include <QPen>
#include <QPixmap>
#include <QPolygonF>
#include <QTransform>
#include <QtGlobal>
#include <algorithm>
#include <stdexcept>

namespace
{
// Píxeles con alfa menor o igual a este valor se consideran transparentes.
constexpr int UMBRAL_ALFA = 24;

// Banderas de volteo que Tiled guarda en los bits altos de cada gid.
constexpr unsigned int VOLTEO_HORIZONTAL = 0x80000000u;
constexpr unsigned int VOLTEO_VERTICAL = 0x40000000u;
constexpr unsigned int VOLTEO_DIAGONAL = 0x20000000u;
constexpr unsigned int MASCARA_GID = 0x1FFFFFFFu;

// Grosor con el que una polilínea de Tiled se convierte en pared.
constexpr double GROSOR_POLILINEA = 6.0;

// Rectángulos más pequeños que esto se ignoran (clics accidentales en Tiled).
constexpr double TAMANIO_MINIMO_COLISION = 2.0;

// Nombres de imágenes que representan superficies que se pisan.
// Se dibujan siempre debajo de los personajes.
const char *const SUPERFICIES_TRANSITABLES[] = {
    "terraza_circular",
    "plataforma_circular_piedra",
    "escalera_",
    "ruina_escalonada",
    "base_piedra",
    "curva_piedra"
};

std::runtime_error errorMapa(const QString &mensaje)
{
    return std::runtime_error(mensaje.toStdString());
}
}

Nivel::Nivel(QGraphicsScene *escena)
    : escena(escena),
      limites(0.0, 0.0, 0.0, 0.0),
      depuracionActiva(false),
      cajaPiesDepuracion(nullptr),
      origenCamara(0.0, 0.0),
      veloPausa(nullptr),
      textoPausa(nullptr),
      textoAviso(nullptr),
      fondoAviso(nullptr),
      tiempoAviso(0.0),
      barraVida(nullptr),
      barraEnergia(nullptr),
      textoVida(nullptr),
      textoEnergia(nullptr),
      fondoDialogo(nullptr),
      retratoDialogo(nullptr),
      nombreDialogo(nullptr),
      textoDialogo(nullptr),
      indicadorDialogo(nullptr),
      paginaActual(0)
{
}

Nivel::~Nivel()
{
    // Cada elemento se retira de la escena antes de liberarlo, así la escena
    // no conserva punteros inválidos ni los borra por segunda vez.
    for (QGraphicsItem *elemento : elementos)
    {
        if (elemento->scene() != nullptr)
            elemento->scene()->removeItem(elemento);
        delete elemento;
    }
    elementos.clear();
}

QRectF Nivel::obtenerLimites() const
{
    return limites;
}

void Nivel::agregarElemento(QGraphicsItem *elemento)
{
    if (elemento == nullptr)
        return;

    escena->addItem(elemento);
    elementos.push_back(elemento);
}

void Nivel::agregarElementoInterfaz(QGraphicsItem *elemento)
{
    if (elemento == nullptr)
        return;

    // Coordenadas de pantalla -> escena: se suma la posición de la cámara.
    elemento->setPos(elemento->pos() + origenCamara);
    agregarElemento(elemento);
    itemsInterfaz.push_back(elemento);
}

QRectF Nivel::areaPantalla() const
{
    // Si el mapa es más pequeño que la pantalla, se usa el tamaño del mapa.
    const double ancho = limites.width() > 0.0 ? std::min(limites.width(), ANCHO_PANTALLA)
                                               : ANCHO_PANTALLA;
    const double alto = limites.height() > 0.0 ? std::min(limites.height(), ALTO_PANTALLA)
                                               : ALTO_PANTALLA;
    return QRectF(0.0, 0.0, ancho, alto);
}

QRectF Nivel::obtenerAreaCamara() const
{
    return areaPantalla().translated(origenCamara);
}

void Nivel::moverCamara(const QPointF &origen)
{
    const QPointF desplazamiento = origen - origenCamara;
    if (desplazamiento.isNull())
        return;

    origenCamara = origen;
    for (QGraphicsItem *item : itemsInterfaz)
        item->setPos(item->pos() + desplazamiento);
}

// ===========================================================================
// Mapa de Tiled
// ===========================================================================

void Nivel::cargarMapaTiled(const QString &rutaMapa)
{
    QFile archivo(rutaMapa);
    if (!archivo.open(QIODevice::ReadOnly))
        throw errorMapa("No se pudo abrir el mapa: " + rutaMapa);

    QJsonParseError errorLectura;
    const QJsonDocument documento = QJsonDocument::fromJson(archivo.readAll(), &errorLectura);
    if (documento.isNull() || !documento.isObject())
        throw errorMapa("El mapa no es un JSON válido (" + rutaMapa + "): "
                        + errorLectura.errorString());

    const QJsonObject mapa = documento.object();

    const int columnas = mapa["width"].toInt();
    const int filas = mapa["height"].toInt();
    const int anchoTile = mapa["tilewidth"].toInt();
    const int altoTile = mapa["tileheight"].toInt();
    if (columnas <= 0 || filas <= 0 || anchoTile <= 0 || altoTile <= 0)
        throw errorMapa("El mapa no indica un tamaño válido: " + rutaMapa);

    limites = QRectF(0.0, 0.0, columnas * anchoTile, filas * altoTile);
    escena->setSceneRect(limites);

    leerTilesets(mapa);

    // Todas las capas de tiles se pintan, en orden, sobre un único lienzo.
    QPixmap lienzo(int(limites.width()), int(limites.height()));
    lienzo.fill(Qt::transparent);
    QPainter pintor(&lienzo);

    const QJsonArray capas = mapa["layers"].toArray();
    for (int i = 0; i < capas.size(); ++i)
    {
        const QJsonObject capa = capas[i].toObject();
        if (!capa["visible"].toBool(true))
            continue;

        const QString tipo = capa["type"].toString();
        const QString nombre = capa["name"].toString().trimmed();

        if (tipo == "tilelayer")
        {
            dibujarCapaTiles(capa, pintor, anchoTile, altoTile, columnas);
        }
        else if (tipo == "objectgroup")
        {
            // La capa se identifica por el nombre que se le dio en Tiled.
            if (nombre.startsWith("Colisi", Qt::CaseInsensitive))
                leerColisiones(capa);
            else if (nombre.startsWith("Puntos", Qt::CaseInsensitive))
                leerPuntosAparicion(capa);
            else if (nombre.startsWith("Vegetaci", Qt::CaseInsensitive))
                crearObjetosDeCapa(capa, i, true, false);
            else if (nombre.startsWith("Objetos", Qt::CaseInsensitive))
                crearObjetosDeCapa(capa, i, false, true);
            else
                crearObjetosDeCapa(capa, i, false, false);
        }
    }
    pintor.end();

    QGraphicsPixmapItem *terreno = new QGraphicsPixmapItem(lienzo);
    terreno->setTransformationMode(Qt::FastTransformation);
    terreno->setZValue(Profundidad::TERRENO);
    agregarElemento(terreno);
}

void Nivel::leerTilesets(const QJsonObject &mapa)
{
    // Cada imagen de un tileset tiene un gid = firstgid + id.
    const QJsonArray tilesets = mapa["tilesets"].toArray();
    for (const QJsonValue &valor : tilesets)
    {
        const QJsonObject tileset = valor.toObject();
        if (tileset.contains("source"))
            throw errorMapa("Tileset externo no soportado: " + tileset["source"].toString()
                            + ". Incrústalo en el mapa desde Tiled.");
        if (!tileset.contains("tiles"))
            throw errorMapa("Tileset sin imágenes individuales: " + tileset["name"].toString());

        const int primerGid = tileset["firstgid"].toInt();
        for (const QJsonValue &valorTile : tileset["tiles"].toArray())
        {
            const QJsonObject tile = valorTile.toObject();
            const QString ruta = ":/" + QDir::cleanPath(tile["image"].toString());
            rutasPorGid[primerGid + tile["id"].toInt()] = ruta;
        }
    }
}

void Nivel::dibujarCapaTiles(const QJsonObject &capa, QPainter &pintor,
                             int anchoTile, int altoTile, int columnas)
{
    if (capa.contains("encoding"))
        throw errorMapa("Capa de tiles comprimida no soportada: " + capa["name"].toString()
                        + ". Guarda el mapa con formato de capa CSV.");

    const QJsonArray datos = capa["data"].toArray();
    pintor.setOpacity(capa["opacity"].toDouble(1.0));

    for (int indice = 0; indice < datos.size(); ++indice)
    {
        const unsigned int gidCompleto = unsigned(datos[indice].toDouble());
        const int gid = int(gidCompleto & MASCARA_GID);
        if (gid == 0)
            continue;   // celda vacía

        auto encontrada = rutasPorGid.find(gid);
        if (encontrada == rutasPorGid.end())
            throw errorMapa("Tile sin imagen en el mapa (gid " + QString::number(gid) + ")");

        const QImage imagen = aplicarVolteo(obtenerImagen(encontrada->second), gidCompleto);

        const int fila = indice / columnas;
        const int columna = indice % columnas;

        // Tiled apoya cada imagen en la esquina inferior izquierda de su celda.
        pintor.drawImage(columna * anchoTile, (fila + 1) * altoTile - imagen.height(), imagen);
    }
    pintor.setOpacity(1.0);
}

void Nivel::crearObjetosDeCapa(const QJsonObject &capa, int indiceCapa,
                               bool primerPlano, bool interactivos)
{
    const double opacidad = capa["opacity"].toDouble(1.0);

    for (const QJsonValue &valor : capa["objects"].toArray())
    {
        const QJsonObject objeto = valor.toObject();
        if (!objeto.contains("gid") || !objeto["visible"].toBool(true))
            continue;   // en estas capas solo se dibujan objetos con imagen

        const unsigned int gidCompleto = unsigned(objeto["gid"].toDouble());
        const int gid = int(gidCompleto & MASCARA_GID);

        auto encontrada = rutasPorGid.find(gid);
        if (encontrada == rutasPorGid.end())
            throw errorMapa("Objeto sin imagen en el mapa (gid " + QString::number(gid) + ")");
        const QString &ruta = encontrada->second;

        // Tamaño exacto del objeto en Tiled (la imagen completa se ajusta a él).
        const QSize tamanio(std::max(1, qRound(objeto["width"].toDouble())),
                            std::max(1, qRound(objeto["height"].toDouble())));

        const QImage imagen = aplicarVolteo(obtenerImagen(ruta), gidCompleto)
                                  .scaled(tamanio, Qt::IgnoreAspectRatio, Qt::FastTransformation);

        // En Tiled, (x, y) de un objeto con imagen es su esquina inferior izquierda.
        const double x = objeto["x"].toDouble();
        const double y = objeto["y"].toDouble();

        QGraphicsPixmapItem *sprite = new QGraphicsPixmapItem(QPixmap::fromImage(imagen));
        sprite->setTransformationMode(Qt::FastTransformation);
        sprite->setOffset(0, -tamanio.height());
        sprite->setPos(qRound(x), qRound(y));
        sprite->setRotation(objeto["rotation"].toDouble());   // gira alrededor de esa esquina
        sprite->setOpacity(opacidad * objeto["opacity"].toDouble(1.0));

        // Base visible: la y de Tiled es el borde inferior de la imagen COMPLETA,
        // que incluye un margen transparente. La base visible es donde el
        // objeto "toca el suelo", igual que la línea de los pies de Robin.
        const QImage &original = obtenerImagen(ruta);
        int filaBase = obtenerFilaBaseVisible(ruta);
        if (gidCompleto & VOLTEO_VERTICAL)
            filaBase = original.height() - 1 - areasVisibles[ruta].top();
        const double escalaY = double(tamanio.height()) / original.height();
        const double baseVisible = (y - tamanio.height()) + (filaBase + 1) * escalaY;

        double profundidadManual = 0.0;
        if (leerPropiedadNumerica(objeto, "profundidad", profundidadManual))
        {
            // Ajuste manual desde Tiled para casos que la regla automática no
            // resuelve (objetos que se solapan en perspectiva). El valor es una
            // "línea de suelo" en coordenadas y de la escena: Robin queda
            // delante si sus pies están más abajo y detrás si están más arriba.
            sprite->setZValue(profundidadManual);
        }
        else if (primerPlano)
        {
            sprite->setZValue(Profundidad::PRIMER_PLANO + indiceCapa);
        }
        else if (esSuperficieTransitable(ruta, objeto["type"].toString()))
        {
            sprite->setZValue(Profundidad::SUPERFICIE + indiceCapa);
        }
        else
        {
            sprite->setZValue(baseVisible);   // delante o detrás de Robin según su base
        }

        agregarElemento(sprite);
        spritesPorId[objeto["id"].toInt()] = sprite;

        if (interactivos)
        {
            const QString nombre = objeto["name"].toString().trimmed();
            if (!nombre.isEmpty())
            {
                ObjetoMapa datos;
                datos.sprite = sprite;
                datos.rutaImagen = ruta;
                datos.rectangulo = QRectF(x, y - tamanio.height(), tamanio.width(), tamanio.height());
                datos.baseVisible = QPointF(x + tamanio.width() / 2.0, baseVisible);
                datos.volteadoHorizontal = (gidCompleto & VOLTEO_HORIZONTAL) != 0;
                datos.volteadoVertical = (gidCompleto & VOLTEO_VERTICAL) != 0;
                objetosInteractivos[nombre] = datos;
            }
        }
    }
}

void Nivel::leerColisiones(const QJsonObject &capa)
{
    for (const QJsonValue &valor : capa["objects"].toArray())
    {
        const QJsonObject objeto = valor.toObject();
        if (objeto["point"].toBool())
            continue;

        const double x = objeto["x"].toDouble();
        const double y = objeto["y"].toDouble();
        const double ancho = objeto["width"].toDouble();
        const double alto = objeto["height"].toDouble();

        QPainterPath forma;
        forma.setFillRule(Qt::WindingFill);

        if (objeto.contains("polygon"))
        {
            // Polígono cerrado: el área interior bloquea el paso.
            QPolygonF poligono;
            for (const QJsonValue &punto : objeto["polygon"].toArray())
                poligono << QPointF(x + punto["x"].toDouble(), y + punto["y"].toDouble());
            forma.addPolygon(poligono);
            forma.closeSubpath();
        }
        else if (objeto.contains("polyline"))
        {
            // Polilínea abierta: se convierte en una pared delgada. Sirve para
            // muros curvos que dejan una abertura (por ejemplo, junto a una escalera).
            const QJsonArray puntos = objeto["polyline"].toArray();
            if (puntos.size() < 2)
                continue;

            QPainterPath linea;
            linea.moveTo(x + puntos[0]["x"].toDouble(), y + puntos[0]["y"].toDouble());
            for (int i = 1; i < puntos.size(); ++i)
                linea.lineTo(x + puntos[i]["x"].toDouble(), y + puntos[i]["y"].toDouble());

            QPainterPathStroker trazo;
            trazo.setWidth(GROSOR_POLILINEA);
            trazo.setCapStyle(Qt::RoundCap);
            trazo.setJoinStyle(Qt::RoundJoin);
            forma = trazo.createStroke(linea);
            forma.setFillRule(Qt::WindingFill);
        }
        else
        {
            if (ancho < TAMANIO_MINIMO_COLISION || alto < TAMANIO_MINIMO_COLISION)
                continue;

            if (objeto["ellipse"].toBool())
                forma.addEllipse(QRectF(x, y, ancho, alto));
            else
                forma.addRect(QRectF(x, y, ancho, alto));
        }

        // Rotación de Tiled: alrededor del punto (x, y) del objeto.
        const double rotacion = objeto["rotation"].toDouble();
        if (!qFuzzyIsNull(rotacion))
        {
            QTransform giro;
            giro.translate(x, y);
            giro.rotate(rotacion);
            giro.translate(-x, -y);
            forma = giro.map(forma);
        }

        formasColision.push_back(forma);
    }
}

void Nivel::leerPuntosAparicion(const QJsonObject &capa)
{
    for (const QJsonValue &valor : capa["objects"].toArray())
    {
        const QJsonObject objeto = valor.toObject();
        const QString nombre = objeto["name"].toString().trimmed();
        if (!nombre.isEmpty())
            puntosAparicion[nombre] = QPointF(objeto["x"].toDouble(), objeto["y"].toDouble());
    }
}

bool Nivel::leerPropiedadNumerica(const QJsonObject &objeto, const QString &nombre,
                                  double &valor)
{
    // Tiled guarda las propiedades personalizadas como una lista de
    // {"name": ..., "type": ..., "value": ...}.
    for (const QJsonValue &propiedad : objeto["properties"].toArray())
    {
        if (propiedad["name"].toString() == nombre && propiedad["value"].isDouble())
        {
            valor = propiedad["value"].toDouble();
            return true;
        }
    }
    return false;
}

bool Nivel::esSuperficieTransitable(const QString &rutaImagen, const QString &tipo) const
{
    // En Tiled se puede forzar con la clase del objeto: "superficie" o "elevado".
    if (tipo.compare("superficie", Qt::CaseInsensitive) == 0)
        return true;
    if (tipo.compare("elevado", Qt::CaseInsensitive) == 0)
        return false;

    for (const char *nombre : SUPERFICIES_TRANSITABLES)
    {
        if (rutaImagen.contains(QLatin1String(nombre)))
            return true;
    }
    return false;
}

QPointF Nivel::obtenerPuntoAparicion(const QString &nombre) const
{
    auto encontrado = puntosAparicion.find(nombre);
    if (encontrado == puntosAparicion.end())
        throw errorMapa("El mapa no tiene el punto de aparición: " + nombre);
    return encontrado->second;
}

const ObjetoMapa *Nivel::obtenerObjetoInteractivo(const QString &nombre) const
{
    auto encontrado = objetosInteractivos.find(nombre);
    return encontrado == objetosInteractivos.end() ? nullptr : &encontrado->second;
}

QPixmap Nivel::prepararImagenParaObjeto(const QString &ruta, const ObjetoMapa &objeto,
                                        bool alinearPorContorno)
{
    unsigned int volteo = 0;
    if (objeto.volteadoHorizontal)
        volteo |= VOLTEO_HORIZONTAL;
    if (objeto.volteadoVertical)
        volteo |= VOLTEO_VERTICAL;

    // Mismo factor de escala que Tiled aplicó a la imagen original del objeto.
    // Así una imagen de otro ancho no se estira.
    const QImage imagenMapa = aplicarVolteo(obtenerImagen(objeto.rutaImagen), volteo);
    const double escalaX = objeto.rectangulo.width() / imagenMapa.width();
    const double escalaY = objeto.rectangulo.height() / imagenMapa.height();

    const QImage nueva = aplicarVolteo(obtenerImagen(ruta), volteo);
    const QSize tamanioNuevo(std::max(1, qRound(nueva.width() * escalaX)),
                             std::max(1, qRound(nueva.height() * escalaY)));
    const QImage escalada = nueva.scaled(tamanioNuevo, Qt::IgnoreAspectRatio,
                                         Qt::FastTransformation);

    const QSize tamanioObjeto(std::max(1, qRound(objeto.rectangulo.width())),
                              std::max(1, qRound(objeto.rectangulo.height())));

    // Posición por defecto: centrada y apoyada en el borde inferior del lienzo.
    QPointF destino((tamanioObjeto.width() - escalada.width()) / 2.0,
                    tamanioObjeto.height() - escalada.height());

    if (alinearPorContorno)
    {
        // Centro de la base del contorno en cada imagen (en px de la escena).
        QRect zonaMapa = calcularAreaVisible(imagenMapa, 250, 70);
        QRect zonaNueva = calcularAreaVisible(nueva, 250, 70);
        if (zonaMapa.isEmpty())
            zonaMapa = calcularAreaVisible(imagenMapa);
        if (zonaNueva.isEmpty())
            zonaNueva = calcularAreaVisible(nueva);

        const QPointF baseMapa((zonaMapa.left() + zonaMapa.width() / 2.0) * escalaX,
                               (zonaMapa.bottom() + 1) * escalaY);
        const QPointF baseNueva((zonaNueva.left() + zonaNueva.width() / 2.0) * escalaX,
                                (zonaNueva.bottom() + 1) * escalaY);
        destino = baseMapa - baseNueva;
    }

    QPixmap lienzo(tamanioObjeto);
    lienzo.fill(Qt::transparent);
    QPainter pintor(&lienzo);
    pintor.drawImage(QPointF(qRound(destino.x()), qRound(destino.y())), escalada);
    pintor.end();
    return lienzo;
}

// ===========================================================================
// Colisiones
// ===========================================================================

bool Nivel::hayColision(const QRectF &caja) const
{
    for (const QPainterPath &forma : formasColision)
    {
        if (forma.intersects(caja))
            return true;
    }
    return false;
}

void Nivel::resolverColisiones(Personaje *personaje, const QPointF &posicionAnterior,
                               const std::vector<QRectF> &obstaculosDinamicos)
{
    if (personaje == nullptr)
        return;

    const QPointF deseada = personaje->obtenerPosicion();
    const QRectF cajaAnterior = personaje->obtenerCajaPies(posicionAnterior);

    // Si ya estaba encima de un obstáculo del mapa (por ejemplo, un punto de
    // aparición mal ubicado), se le deja moverse para que pueda salir.
    if (hayColision(cajaAnterior))
        return;

    // Área compartida entre dos cajas (0 si no se tocan).
    auto areaSolape = [](const QRectF &a, const QRectF &b) {
        const QRectF comun = a.intersected(b);
        return comun.isEmpty() ? 0.0 : comun.width() * comun.height();
    };

    // ¿La posición de prueba choca con el mapa o con otro personaje?
    auto bloqueada = [&](const QPointF &prueba) {
        const QRectF caja = personaje->obtenerCajaPies(prueba);
        if (hayColision(caja))
            return true;

        for (const QRectF &obstaculo : obstaculosDinamicos)
        {
            const double despues = areaSolape(caja, obstaculo);
            if (despues <= 0.0)
                continue;
            // Si ya se solapaban, se acepta el movimiento que no lo empeora.
            const double antes = areaSolape(cajaAnterior, obstaculo);
            if (antes <= 0.0 || despues > antes)
                return true;
        }
        return false;
    };

    QPointF resultado = posicionAnterior;

    // Eje horizontal
    const QPointF pruebaX(deseada.x(), posicionAnterior.y());
    if (!bloqueada(pruebaX))
        resultado.setX(deseada.x());

    // Eje vertical (partiendo de lo que ya se aceptó en x)
    const QPointF pruebaY(resultado.x(), deseada.y());
    if (!bloqueada(pruebaY))
        resultado.setY(deseada.y());

    personaje->establecerPosicion(resultado);
}

void Nivel::restringirALimites(Personaje *personaje) const
{
    if (personaje == nullptr)
        return;

    // La posición es el centro inferior del sprite.
    const QSizeF tamanio = personaje->obtenerTamanio();
    const double mitadAncho = tamanio.width() / 2.0;

    const double minX = limites.left() + mitadAncho;
    const double maxX = limites.right() - mitadAncho;
    const double minY = limites.top() + tamanio.height();
    const double maxY = limites.bottom();

    QPointF posicion = personaje->obtenerPosicion();
    posicion.setX(qBound(minX, posicion.x(), maxX));
    posicion.setY(qBound(minY, posicion.y(), maxY));

    personaje->establecerPosicion(posicion);
}

// ===========================================================================
// Depuración
// ===========================================================================

void Nivel::alternarDepuracion()
{
    depuracionActiva = !depuracionActiva;

    // Los ítems se crean la primera vez y luego solo se muestran u ocultan.
    if (itemsDepuracion.empty() && depuracionActiva)
    {
        const QPen borde(QColor(255, 40, 40), 1.0);
        const QBrush relleno(QColor(255, 40, 40, 70));

        for (const QPainterPath &forma : formasColision)
        {
            QGraphicsPathItem *dibujo = new QGraphicsPathItem(forma);
            dibujo->setPen(borde);
            dibujo->setBrush(relleno);
            dibujo->setZValue(Profundidad::DEPURACION);
            agregarElemento(dibujo);
            itemsDepuracion.push_back(dibujo);
            dibujosColision.push_back(dibujo);
        }

        cajaPiesDepuracion = new QGraphicsRectItem();
        cajaPiesDepuracion->setPen(QPen(QColor(40, 160, 255), 1.0));
        cajaPiesDepuracion->setBrush(QColor(40, 160, 255, 90));
        cajaPiesDepuracion->setZValue(Profundidad::DEPURACION + 1);
        agregarElemento(cajaPiesDepuracion);
        itemsDepuracion.push_back(cajaPiesDepuracion);
    }

    for (QGraphicsItem *item : itemsDepuracion)
        item->setVisible(depuracionActiva);
}

void Nivel::actualizarDepuracion(const Personaje *personaje)
{
    if (depuracionActiva && cajaPiesDepuracion != nullptr && personaje != nullptr)
        cajaPiesDepuracion->setRect(personaje->obtenerCajaPies(personaje->obtenerPosicion()));
}

// ===========================================================================
// Imágenes
// ===========================================================================

const QImage &Nivel::obtenerImagen(const QString &ruta)
{
    auto encontrada = imagenesCargadas.find(ruta);
    if (encontrada != imagenesCargadas.end())
        return encontrada->second;

    QImage imagen(ruta);
    if (imagen.isNull())
        throw errorMapa("No se pudo cargar el recurso: " + ruta
                        + "\n¿Está registrado en recursos.qrc?");

    return imagenesCargadas.emplace(ruta, imagen.convertToFormat(QImage::Format_ARGB32))
        .first->second;
}

int Nivel::obtenerFilaBaseVisible(const QString &ruta)
{
    auto encontrada = areasVisibles.find(ruta);
    if (encontrada == areasVisibles.end())
    {
        const QRect area = calcularAreaVisible(obtenerImagen(ruta));
        if (area.isEmpty())
            throw errorMapa("El recurso no tiene píxeles visibles: " + ruta);
        encontrada = areasVisibles.emplace(ruta, area).first;
    }
    return encontrada->second.bottom();
}

const QImage &Nivel::obtenerImagenRecortada(const QString &ruta)
{
    auto encontrada = imagenesRecortadas.find(ruta);
    if (encontrada != imagenesRecortadas.end())
        return encontrada->second;

    const QImage &original = obtenerImagen(ruta);
    const QRect area = calcularAreaVisible(original);
    if (area.isEmpty())
        throw errorMapa("El recurso no tiene píxeles visibles: " + ruta);

    return imagenesRecortadas.emplace(ruta, original.copy(area)).first->second;
}

QImage Nivel::aplicarVolteo(const QImage &imagen, unsigned int gid)
{
    if ((gid & (VOLTEO_HORIZONTAL | VOLTEO_VERTICAL | VOLTEO_DIAGONAL)) == 0)
        return imagen;

    // Orden de Tiled: primero el volteo diagonal, luego horizontal y vertical.
    QTransform transformacion;
    if (gid & VOLTEO_DIAGONAL)
        transformacion = QTransform(0, 1, 1, 0, 0, 0);   // intercambia x e y
    if (gid & VOLTEO_HORIZONTAL)
        transformacion = transformacion * QTransform::fromScale(-1, 1);
    if (gid & VOLTEO_VERTICAL)
        transformacion = transformacion * QTransform::fromScale(1, -1);

    return imagen.transformed(transformacion, Qt::FastTransformation);
}

QRect Nivel::calcularAreaVisible(const QImage &imagen, int umbralAlfa, int luminanciaMaxima)
{
    const int umbral = umbralAlfa < 0 ? UMBRAL_ALFA : umbralAlfa;
    int minX = imagen.width();
    int minY = imagen.height();
    int maxX = -1;
    int maxY = -1;

    for (int y = 0; y < imagen.height(); ++y)
    {
        const QRgb *fila = reinterpret_cast<const QRgb *>(imagen.constScanLine(y));
        for (int x = 0; x < imagen.width(); ++x)
        {
            if (qAlpha(fila[x]) > umbral && qGray(fila[x]) < luminanciaMaxima)
            {
                minX = std::min(minX, x);
                maxX = std::max(maxX, x);
                minY = std::min(minY, y);
                maxY = std::max(maxY, y);
            }
        }
    }

    if (maxX < 0)
        return QRect();

    return QRect(QPoint(minX, minY), QPoint(maxX, maxY));
}

// ===========================================================================
// Sprites sueltos (se conserva de los bloques anteriores)
// ===========================================================================

QGraphicsPixmapItem *Nivel::colocarSpriteEstatico(const QString &ruta,
                                                  const QPointF &base,
                                                  const QSizeF &tamanioMaximo,
                                                  TipoProfundidad tipo)
{
    const QImage &original = obtenerImagenRecortada(ruta);

    QSize tamanio = original.size();
    if (tamanioMaximo.width() > 0.0 && tamanioMaximo.height() > 0.0)
        tamanio.scale(tamanioMaximo.toSize(), Qt::KeepAspectRatio);
    else if (tamanioMaximo.width() > 0.0)
        tamanio = QSize(qRound(tamanioMaximo.width()),
                        qRound(original.height() * tamanioMaximo.width() / original.width()));
    else if (tamanioMaximo.height() > 0.0)
        tamanio = QSize(qRound(original.width() * tamanioMaximo.height() / original.height()),
                        qRound(tamanioMaximo.height()));

    tamanio = tamanio.expandedTo(QSize(1, 1));

    const QPixmap imagen = QPixmap::fromImage(
        original.scaled(tamanio, Qt::IgnoreAspectRatio, Qt::FastTransformation));

    QGraphicsPixmapItem *sprite = new QGraphicsPixmapItem(imagen);
    sprite->setTransformationMode(Qt::FastTransformation);
    sprite->setOffset(-tamanio.width() / 2, -tamanio.height());
    sprite->setPos(qRound(base.x()), qRound(base.y()));

    if (tipo == TipoProfundidad::Superficie)
        sprite->setZValue(Profundidad::SUPERFICIE);
    else
        sprite->setZValue(base.y());

    agregarElemento(sprite);
    return sprite;
}

// ===========================================================================
// Acciones, colisiones removibles y cuadro de diálogo
// ===========================================================================

bool Nivel::haFinalizado() const
{
    return false;
}

int Nivel::numeroNivel() const
{
    return 0;
}

void Nivel::procesarAccion(Accion accion)
{
    // Por defecto la única acción común es avanzar un diálogo abierto.
    if (accion == Accion::Interactuar && dialogoAbierto())
        avanzarDialogo();
}

QRectF Nivel::eliminarColisionesDentroDe(const QRectF &zona)
{
    QRectF eliminadas;

    for (std::size_t i = 0; i < formasColision.size();)
    {
        if (zona.contains(formasColision[i].boundingRect()))
        {
            eliminadas = eliminadas.united(formasColision[i].boundingRect());
            formasColision.erase(formasColision.begin() + long(i));

            // Si ya existía su dibujo de depuración, se oculta y deja de alternarse.
            if (i < dibujosColision.size())
            {
                QGraphicsItem *dibujo = dibujosColision[i];
                dibujo->setVisible(false);
                itemsDepuracion.erase(std::remove(itemsDepuracion.begin(),
                                                  itemsDepuracion.end(), dibujo),
                                      itemsDepuracion.end());
                dibujosColision.erase(dibujosColision.begin() + long(i));
            }
        }
        else
        {
            ++i;
        }
    }
    return eliminadas;
}

void Nivel::crearCuadroDialogo()
{
    // Medidas relativas a la escena: franja inferior con margen.
    const double margen = 12.0;
    const double alto = 132.0;
    const QRectF pantalla = areaPantalla();
    const QRectF caja(pantalla.left() + margen, pantalla.bottom() - alto - margen,
                      pantalla.width() - 2 * margen, alto);

    fondoDialogo = new QGraphicsRectItem(caja);
    fondoDialogo->setBrush(QColor(20, 24, 18, 225));
    fondoDialogo->setPen(QPen(QColor(205, 180, 120), 3.0));
    fondoDialogo->setZValue(Profundidad::INTERFAZ);
    agregarElementoInterfaz(fondoDialogo);

    retratoDialogo = new QGraphicsPixmapItem();
    retratoDialogo->setPos(caja.left() + 12, caja.top() + 11);
    retratoDialogo->setTransformationMode(Qt::SmoothTransformation);
    retratoDialogo->setZValue(Profundidad::INTERFAZ + 1);
    agregarElementoInterfaz(retratoDialogo);

    QFont fuenteNombre;
    fuenteNombre.setPointSize(12);
    fuenteNombre.setBold(true);

    nombreDialogo = new QGraphicsSimpleTextItem();
    nombreDialogo->setFont(fuenteNombre);
    nombreDialogo->setBrush(QColor(240, 205, 120));
    nombreDialogo->setPos(caja.left() + 136, caja.top() + 10);
    nombreDialogo->setZValue(Profundidad::INTERFAZ + 1);
    agregarElementoInterfaz(nombreDialogo);

    QFont fuenteTexto;
    fuenteTexto.setPointSize(12);

    textoDialogo = new QGraphicsTextItem();
    textoDialogo->setFont(fuenteTexto);
    textoDialogo->setDefaultTextColor(QColor(245, 240, 225));
    textoDialogo->setTextWidth(caja.width() - 136 - 20);
    textoDialogo->setPos(caja.left() + 132, caja.top() + 34);
    textoDialogo->setZValue(Profundidad::INTERFAZ + 1);
    agregarElementoInterfaz(textoDialogo);

    indicadorDialogo = new QGraphicsSimpleTextItem("E ▸");
    indicadorDialogo->setFont(fuenteNombre);
    indicadorDialogo->setBrush(QColor(240, 205, 120));
    indicadorDialogo->setPos(caja.right() - 44, caja.bottom() - 28);
    indicadorDialogo->setZValue(Profundidad::INTERFAZ + 1);
    agregarElementoInterfaz(indicadorDialogo);
}

void Nivel::mostrarDialogo(const QString &nombre, const QString &rutaRetrato,
                           const std::vector<QString> &paginas)
{
    if (paginas.empty())
        return;

    if (fondoDialogo == nullptr)
        crearCuadroDialogo();

    nombreDialogo->setText(nombre);

    // El retrato solo se vuelve a escalar si cambió.
    if (rutaRetrato != rutaRetratoActual)
    {
        rutaRetratoActual = rutaRetrato;
        const QImage &retrato = obtenerImagen(rutaRetrato);
        retratoDialogo->setPixmap(QPixmap::fromImage(
            retrato.scaled(110, 110, Qt::KeepAspectRatio, Qt::SmoothTransformation)));
    }

    paginasDialogo = paginas;
    paginaActual = 0;
    mostrarPaginaActual();

    fondoDialogo->setVisible(true);
    retratoDialogo->setVisible(true);
    nombreDialogo->setVisible(true);
    textoDialogo->setVisible(true);
    indicadorDialogo->setVisible(true);
}

void Nivel::mostrarPaginaActual()
{
    textoDialogo->setPlainText(paginasDialogo[paginaActual]);
    // En la última página el indicador señala que E cierra el diálogo.
    indicadorDialogo->setText(paginaActual + 1 < paginasDialogo.size() ? "E ▸" : "E ✕");
}

void Nivel::avanzarDialogo()
{
    if (!dialogoAbierto())
        return;

    ++paginaActual;
    if (paginaActual < paginasDialogo.size())
    {
        mostrarPaginaActual();
        return;
    }

    // No hay más páginas: se cierra.
    paginasDialogo.clear();
    paginaActual = 0;
    fondoDialogo->setVisible(false);
    retratoDialogo->setVisible(false);
    nombreDialogo->setVisible(false);
    textoDialogo->setVisible(false);
    indicadorDialogo->setVisible(false);
}

bool Nivel::dialogoAbierto() const
{
    return fondoDialogo != nullptr && fondoDialogo->isVisible();
}

// ===========================================================================
// Profundidad por id y HUD
// ===========================================================================

void Nivel::fijarProfundidadObjeto(int idTiled, double profundidad)
{
    auto encontrado = spritesPorId.find(idTiled);
    if (encontrado != spritesPorId.end())
        encontrado->second->setZValue(profundidad);
}

void Nivel::crearHUD()
{
    const QRectF pantalla = areaPantalla();
    const QPointF origen(pantalla.left() + 14, pantalla.top() + 12);
    const double ancho = 180.0;
    const double alto = 14.0;

    QFont fuente;
    fuente.setPointSize(9);
    fuente.setBold(true);

    // Dos filas: vida y energía. Cada una con fondo, barra y texto.
    QGraphicsRectItem **barras[] = {&barraVida, &barraEnergia};
    QGraphicsSimpleTextItem **textos[] = {&textoVida, &textoEnergia};
    const QColor colores[] = {QColor(200, 50, 50), QColor(70, 150, 230)};

    for (int i = 0; i < 2; ++i)
    {
        const QRectF marco(origen.x() + 84, origen.y() + i * (alto + 8), ancho, alto);

        QGraphicsRectItem *fondo = new QGraphicsRectItem(marco.adjusted(-2, -2, 2, 2));
        fondo->setBrush(QColor(20, 20, 20, 200));
        fondo->setPen(QPen(QColor(205, 180, 120), 1.5));
        fondo->setZValue(Profundidad::INTERFAZ);
        agregarElementoInterfaz(fondo);

        *barras[i] = new QGraphicsRectItem(marco);
        (*barras[i])->setBrush(colores[i]);
        (*barras[i])->setPen(Qt::NoPen);
        (*barras[i])->setZValue(Profundidad::INTERFAZ + 1);
        agregarElementoInterfaz(*barras[i]);

        *textos[i] = new QGraphicsSimpleTextItem();
        (*textos[i])->setFont(fuente);
        (*textos[i])->setBrush(QColor(245, 240, 225));
        (*textos[i])->setPos(origen.x(), marco.top() - 2);
        (*textos[i])->setZValue(Profundidad::INTERFAZ + 1);
        agregarElementoInterfaz(*textos[i]);
    }
}

void Nivel::actualizarHUD(int vida, int vidaMaxima, double energia, double energiaMaxima)
{
    if (barraVida == nullptr)
        crearHUD();

    const double ancho = 180.0;
    const double fraccionVida = vidaMaxima > 0 ? qBound(0.0, double(vida) / vidaMaxima, 1.0) : 0.0;
    const double fraccionEnergia = energiaMaxima > 0 ? qBound(0.0, energia / energiaMaxima, 1.0) : 0.0;

    QRectF rect = barraVida->rect();
    rect.setWidth(ancho * fraccionVida);
    barraVida->setRect(rect);

    rect = barraEnergia->rect();
    rect.setWidth(ancho * fraccionEnergia);
    barraEnergia->setRect(rect);

    textoVida->setText(QString("Vida %1").arg(vida));
    textoEnergia->setText(QString("Energía %1").arg(int(energia)));
}

// ===========================================================================
// Normalización de fotogramas y avisos breves
// ===========================================================================

FotogramasNormalizados Nivel::normalizarFotogramas(const std::vector<QString> &rutas,
                                                   double tamanio, bool igualarCadaFotograma,
                                                   int umbralAlfa, int luminanciaMaxima)
{
    FotogramasNormalizados resultado;
    if (rutas.empty())
        return resultado;

    // 1. Zona de referencia de cada fotograma (núcleo opaco o zona visible).
    std::vector<const QImage *> imagenes;
    std::vector<QRect> zonas;
    QRect zonaComun;
    for (const QString &ruta : rutas)
    {
        const QImage &imagen = obtenerImagen(ruta);
        const QRect zona = calcularAreaVisible(imagen, umbralAlfa, luminanciaMaxima);
        if (zona.isEmpty())
            throw errorMapa("El recurso no tiene píxeles visibles: " + ruta);
        imagenes.push_back(&imagen);
        zonas.push_back(zona);
        zonaComun = zonaComun.united(zona);
    }

    // 2. Factor de escala de cada fotograma y posición de su ancla (centro de
    //    la base de la zona de referencia) ya escalada.
    std::vector<double> factores;
    std::vector<QPointF> anclas;
    for (std::size_t i = 0; i < imagenes.size(); ++i)
    {
        const QRect &zona = igualarCadaFotograma ? zonas[i] : zonaComun;
        const double factor = igualarCadaFotograma ? tamanio / zonas[i].width()
                                                   : tamanio / zonaComun.height();
        factores.push_back(factor);
        anclas.push_back(QPointF((zona.left() + zona.width() / 2.0) * factor,
                                 (zona.bottom() + 1) * factor));
    }

    // 3. Lienzo común: cabe cualquier fotograma con su ancla en el mismo punto.
    double izquierda = 0, derecha = 0, arriba = 0, abajo = 0;
    for (std::size_t i = 0; i < imagenes.size(); ++i)
    {
        const double ancho = imagenes[i]->width() * factores[i];
        const double alto = imagenes[i]->height() * factores[i];
        izquierda = std::max(izquierda, anclas[i].x());
        derecha = std::max(derecha, ancho - anclas[i].x());
        arriba = std::max(arriba, anclas[i].y());
        abajo = std::max(abajo, alto - anclas[i].y());
    }
    const QSize lienzo(std::max(1, qRound(izquierda + derecha)), std::max(1, qRound(arriba + abajo)));

    for (std::size_t i = 0; i < imagenes.size(); ++i)
    {
        const QSize tamanioEscalado(std::max(1, qRound(imagenes[i]->width() * factores[i])),
                                    std::max(1, qRound(imagenes[i]->height() * factores[i])));
        QPixmap fotograma(lienzo);
        fotograma.fill(Qt::transparent);
        QPainter pintor(&fotograma);
        pintor.setRenderHint(QPainter::SmoothPixmapTransform);
        pintor.drawImage(QRectF(izquierda - anclas[i].x(), arriba - anclas[i].y(),
                                tamanioEscalado.width(), tamanioEscalado.height()),
                         *imagenes[i]);
        pintor.end();
        resultado.fotogramas.push_back(fotograma);
    }

    // 4. Anclas en el lienzo común.
    resultado.anclaBase = QPointF(izquierda, arriba);
    if (igualarCadaFotograma)
    {
        const double altoNucleo = zonas.front().height() * factores.front();
        resultado.anclaCentro = QPointF(izquierda, arriba - altoNucleo / 2.0);
    }
    else
    {
        resultado.anclaCentro = QPointF(izquierda, arriba - zonaComun.height() * factores.front() / 2.0);
    }
    return resultado;
}

void Nivel::mostrarPausa(bool visible)
{
    if (veloPausa == nullptr)
    {
        const QRectF pantalla = areaPantalla();
        veloPausa = new QGraphicsRectItem(pantalla);
        veloPausa->setBrush(QColor(0, 0, 0, 150));
        veloPausa->setPen(Qt::NoPen);
        veloPausa->setZValue(Profundidad::INTERFAZ + 50);
        agregarElementoInterfaz(veloPausa);

        textoPausa = new QGraphicsSimpleTextItem("Pausa\n\nEsc para continuar");
        QFont fuente;
        fuente.setPointSize(20);
        fuente.setBold(true);
        textoPausa->setFont(fuente);
        textoPausa->setBrush(QColor(245, 230, 190));
        const QRectF medida = textoPausa->boundingRect();
        textoPausa->setPos(pantalla.center().x() - medida.width() / 2.0,
                           pantalla.center().y() - medida.height() / 2.0);
        textoPausa->setZValue(Profundidad::INTERFAZ + 51);
        agregarElementoInterfaz(textoPausa);
    }

    veloPausa->setVisible(visible);
    textoPausa->setVisible(visible);
}

void Nivel::mostrarAviso(const QString &texto)
{
    if (textoAviso == nullptr)
    {
        QFont fuente;
        fuente.setPointSize(11);
        fuente.setBold(true);

        fondoAviso = new QGraphicsRectItem();
        fondoAviso->setBrush(QColor(20, 20, 20, 190));
        fondoAviso->setPen(QPen(QColor(205, 180, 120), 1.5));
        fondoAviso->setZValue(Profundidad::INTERFAZ + 2);
        agregarElementoInterfaz(fondoAviso);

        textoAviso = new QGraphicsSimpleTextItem();
        textoAviso->setFont(fuente);
        textoAviso->setBrush(QColor(250, 230, 160));
        textoAviso->setZValue(Profundidad::INTERFAZ + 3);
        agregarElementoInterfaz(textoAviso);
    }

    // Centrado en la parte superior de la pantalla. El texto se ubica en
    // coordenadas de pantalla + cámara; el fondo conserva la posición de la
    // cámara y su rectángulo va en coordenadas de pantalla.
    textoAviso->setText(texto);
    const QRectF pantalla = areaPantalla();
    const QRectF medida = textoAviso->boundingRect();
    const QPointF posicion(pantalla.center().x() - medida.width() / 2.0, pantalla.top() + 14.0);
    textoAviso->setPos(origenCamara + posicion);
    fondoAviso->setRect(QRectF(posicion, medida.size()).adjusted(-10, -5, 10, 5));

    textoAviso->setVisible(true);
    fondoAviso->setVisible(true);
    tiempoAviso = 1.6;   // segundos visible
}

void Nivel::actualizarAvisos(double dt)
{
    if (textoAviso == nullptr || tiempoAviso <= 0.0)
        return;

    tiempoAviso -= dt;
    if (tiempoAviso <= 0.0)
    {
        textoAviso->setVisible(false);
        fondoAviso->setVisible(false);
    }
}

#include "juego.h"

#include <QApplication>
#include <QInputDialog>
#include <QMessageBox>
#include <QStringList>
#include <exception>

int main(int argc, char *argv[])
{
    QApplication a(argc, argv);

    // Selección de dificultad al iniciar (no cambia durante la partida).
    const QStringList opciones = {"Fácil", "Normal", "Difícil"};
    bool aceptado = false;
    const QString eleccion = QInputDialog::getItem(nullptr, "Robin - El misterio de Teyuna",
                                                   "Elige la dificultad:", opciones,
                                                   1, false, &aceptado);
    if (!aceptado)
        return 0;

    Dificultad dificultad = Dificultad::Normal;
    if (eleccion == opciones[0])
        dificultad = Dificultad::Facil;
    else if (eleccion == opciones[2])
        dificultad = Dificultad::Dificil;

    try
    {
        Juego juego(dificultad);
        juego.show();
        return a.exec();
    }
    catch (const std::exception &error)
    {
        // Recurso esencial ausente u otro error de inicialización.
        QMessageBox::critical(nullptr, "Error al iniciar Teyuna", error.what());
        return 1;
    }
}

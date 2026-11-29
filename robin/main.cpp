#include "juego.h"

#include <QApplication>
#include <QMessageBox>
#include <exception>

int main(int argc, char *argv[])
{
    QApplication a(argc, argv);

    try
    {
        Juego juego;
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

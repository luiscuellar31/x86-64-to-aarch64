#ifndef AYUDA_PRUEBAS_GRAFICAS_HPP
#define AYUDA_PRUEBAS_GRAFICAS_HPP

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QHostAddress>
#include <QTcpServer>
#include <cassert>
#include <functional>

// Atiende los eventos de la aplicacion hasta que se cumple la condicion. Devuelve false si
// pasa el tiempo indicado sin que se cumpla.
inline bool esperarHasta(const std::function<bool()>& condicion, int milisegundos = 5000) {
    QElapsedTimer cronometro;
    cronometro.start();
    while (!condicion()) {
        if (cronometro.elapsed() > milisegundos) {
            return false;
        }
        QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
    }
    return true;
}

// Puerto de 127.0.0.1 en el que no escucha nadie: el sistema lo asigna y se libera enseguida.
inline int puertoSinServicio() {
    QTcpServer servidor;
    assert(servidor.listen(QHostAddress::LocalHost, 0));
    int puerto = servidor.serverPort();
    servidor.close();
    return puerto;
}

#endif // AYUDA_PRUEBAS_GRAFICAS_HPP

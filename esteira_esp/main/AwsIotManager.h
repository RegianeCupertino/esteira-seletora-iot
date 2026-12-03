#pragma once

class AwsIotManager {
public:
    static void iniciarWiFi(const char* ssid, const char* senha);
    static void iniciarMqtt();
    static void publicarContagem(int totalTampas, int vermelho, int azul, const char* corAtual);
};
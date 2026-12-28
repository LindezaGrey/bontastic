#pragma once

#include <string>

class NimBLEService;

enum class Paper : char
{
    Mesh = 'M', Text = 'T', Info = 'I', Logo = 'L', Timed = 'C', Qr = 'Q', Feed = 'F'
};

void setupPrintMirror(NimBLEService *service);
void disconnectPrintMirror();
void mirrorPrint(Paper type, const std::string &body = {});

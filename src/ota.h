#pragma once
#include <WebServer.h>

#include <string>

// Nimmt eine hochgeladene -update.bin entgegen und schreibt sie in den freien
// Programmbereich.
void otaChunk(HTTPRaw &raw, size_t size, const std::string &refused);
std::string otaError();  // leer: erfolgreich, Neustart aktiviert die neue Version

// Neue Version nach erfolgreichem Start bestätigen. Stürzt sie vorher ab,
// startet das Gerät wieder die alte.
void otaConfirm();

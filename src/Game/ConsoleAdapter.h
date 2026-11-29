#pragma once

#include <string_view>

// Konsolenbefehle des Spiels über UKismetSystemLibrary::ExecuteConsoleCommand, etwa für Listen-Server und Beitritt.
namespace Game
{
// Nur auf dem Game Thread. Falsch, wenn Welt oder Funktion nicht gefunden wurden.
bool ExecuteConsoleCommand(std::wstring_view Command);

// Reise wie das Spiel über LoadingSubSystem.SeamlessTravelToLevel, mit Ladebild und nativem Ladeablauf (OnLoadingFinished, Nacht).
// Level ist ein Objektpfad, etwa "/Game/Maps/DDDynamic_Map.DDDynamic_Map". Beim Host leitet TravelPatches den Reiseschritt auf
// servertravel um, der Client kommt mit. Nur Game Thread; falsch, wenn Subsystem, Funktion oder Parameter fehlen.
bool TravelWithLoading(std::string_view Level);
}

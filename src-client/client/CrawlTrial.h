#pragma once
#include <string>
class Packet;
class PacketSender;
namespace tacz::client::crawltrial {
void registerCommands();
void clear();
void refresh();
void key(bool down,bool eligible);
void inject(PacketSender const&,Packet&);
std::string fields(PacketSender const&,Packet const&);
}

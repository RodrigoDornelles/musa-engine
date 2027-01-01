#include "common.hpp"

namespace musa::script {

namespace {

void multiplayer_player_id(WrenVM* vm) { wrenSetSlotDouble(vm, 0, vm_of(vm).host().session.player_id()); }
void multiplayer_player_count(WrenVM* vm) { wrenSetSlotDouble(vm, 0, vm_of(vm).host().session.player_count()); }
void multiplayer_is_host(WrenVM* vm) { wrenSetSlotBool(vm, 0, vm_of(vm).host().session.is_host()); }
void multiplayer_state(WrenVM* vm) { wrenSetSlotDouble(vm, 0, static_cast<double>(vm_of(vm).host().session.state())); }
void multiplayer_listing(WrenVM* vm) { wrenSetSlotDouble(vm, 0, static_cast<double>(vm_of(vm).host().session.listing())); }
void multiplayer_room_count(WrenVM* vm) { wrenSetSlotDouble(vm, 0, static_cast<double>(vm_of(vm).host().session.rooms().size())); }
void multiplayer_refresh(WrenVM* vm) { vm_of(vm).host().session.refresh(); }
void multiplayer_leave(WrenVM* vm) { vm_of(vm).host().session.leave(); }

void multiplayer_send(WrenVM* vm) {
    std::string text;
    if (require_text(vm, 1, text)) vm_of(vm).host().session.send(text);
}

void multiplayer_receive(WrenVM* vm) {
    net::Message message;
    if (!vm_of(vm).host().session.receive(message)) return wrenSetSlotNull(vm, 0);
    wrenEnsureSlots(vm, 2);
    wrenSetSlotNewList(vm, 0);
    wrenSetSlotDouble(vm, 1, message.from);
    wrenInsertInList(vm, 0, -1, 1);
    wrenSetSlotBytes(vm, 1, message.text.data(), message.text.size());
    wrenInsertInList(vm, 0, -1, 1);
}

void multiplayer_peers(WrenVM* vm) {
    const auto peers = vm_of(vm).host().session.peers();
    wrenEnsureSlots(vm, 2);
    wrenSetSlotNewList(vm, 0);
    for (const std::uint16_t peer : peers) {
        wrenSetSlotDouble(vm, 1, peer);
        wrenInsertInList(vm, 0, -1, 1);
    }
}

void multiplayer_room(WrenVM* vm) {
    double index = 0;
    if (!require_number(vm, 1, index)) return;
    const auto rooms = vm_of(vm).host().session.rooms();
    if (index < 0 || index >= static_cast<double>(rooms.size())) return fail(vm, "no such room");
    const net::RoomInfo& room = rooms[static_cast<std::size_t>(index)];
    wrenEnsureSlots(vm, 3);
    wrenSetSlotNewList(vm, 0);
    wrenSetSlotString(vm, 2, room.name.c_str());
    wrenInsertInList(vm, 0, -1, 2);
    wrenSetSlotString(vm, 2, room.region.c_str());
    wrenInsertInList(vm, 0, -1, 2);
    wrenSetSlotDouble(vm, 2, room.players);
    wrenInsertInList(vm, 0, -1, 2);
    wrenSetSlotDouble(vm, 2, room.capacity);
    wrenInsertInList(vm, 0, -1, 2);
    wrenSetSlotBool(vm, 2, room.joinable);
    wrenInsertInList(vm, 0, -1, 2);
}

void multiplayer_create_room(WrenVM* vm) {
    std::string name;
    double capacity = 0;
    if (require_text(vm, 1, name) && require_number(vm, 2, capacity)) vm_of(vm).host().session.create_room(name, static_cast<unsigned>(capacity));
}

void multiplayer_join_room(WrenVM* vm) {
    double index = 0;
    if (require_number(vm, 1, index)) vm_of(vm).host().session.join_room(static_cast<std::size_t>(index));
}

}

void register_multiplayer(Table& table) {
        table.add(true, "Multiplayer", "playerId", multiplayer_player_id);
        table.add(true, "Multiplayer", "playerCount", multiplayer_player_count);
        table.add(true, "Multiplayer", "isHost", multiplayer_is_host);
        table.add(true, "Multiplayer", "state_", multiplayer_state);
        table.add(true, "Multiplayer", "listing_", multiplayer_listing);
        table.add(true, "Multiplayer", "roomCount_", multiplayer_room_count);
        table.add(true, "Multiplayer", "room_(_)", multiplayer_room);
        table.add(true, "Multiplayer", "refresh()", multiplayer_refresh);
        table.add(true, "Multiplayer", "createRoom(_,_)", multiplayer_create_room);
        table.add(true, "Multiplayer", "joinRoom(_)", multiplayer_join_room);
        table.add(true, "Multiplayer", "leave()", multiplayer_leave);
        table.add(true, "Multiplayer", "send(_)", multiplayer_send);
        table.add(true, "Multiplayer", "receive()", multiplayer_receive);
        table.add(true, "Multiplayer", "peers", multiplayer_peers);
}

}

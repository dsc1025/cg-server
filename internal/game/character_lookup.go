package game

import "github.com/dsc1025/cg-server/internal/session"

func (w *World) CharacterSession(number int) (session.ID, bool) {
	i := number - w.players.base
	if uint(i) < uint(len(w.players.entries)) {
		if p := w.players.entries[i].value; p != nil {
			return p.Session, true
		}
	}
	return session.ID{}, false
}

func (w *World) PetByNumber(number int) (OwnedPet, bool) {
	i := number - w.pets.base
	if uint(i) < uint(len(w.pets.entries)) {
		if p := w.pets.entries[i].value; p != nil {
			return *p, true
		}
	}
	return OwnedPet{}, false
}

func (w *World) NPCByNumber(number int) (*NPC, *BattleActor) {
	i := number - w.npcs.base
	if uint(i) >= uint(len(w.npcs.entries)) {
		return nil, nil
	}
	n := w.npcs.entries[i].value
	if n == nil || n.Definition != nil {
		return n, nil
	}
	for _, b := range w.battles.entries {
		if b.value == nil {
			continue
		}
		e := b.value.Entry(number)
		if e != nil && e.Actor.Spawn != nil {
			if slot, ok := w.npcs.Lookup(e.Actor.Spawn.Slot); ok && slot == n {
				return nil, &e.Actor
			}
		}
	}
	return nil, nil
}

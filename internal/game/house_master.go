package game

import (
	"slices"

	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/resource"
)

func (w *World) houseRoom(id int32) *[18]int32 {
	for i := range w.Objects.data.Rooms {
		r := &w.Objects.data.Rooms[i]
		if r[0] == id {
			return r
		}
	}
	return nil
}

func (w *World) HouseInstance(id int32, actor int) (Cell, bool) {
	r := w.houseRoom(id)
	if r == nil {
		return Cell{}, false
	}
	floor := int64(r[15])
	if r[1] == 0 {
		floor += int64(actor) + 1
	}
	if floor <= 0 || floor > int64(r[16]) {
		return Cell{}, false
	}
	m := w.Objects.data.FindMap(resource.Location{Group: 3, Floor: uint32(floor)})
	if m == nil || m.HouseRoom != id {
		return Cell{}, false
	}
	return Cell{3, int32(floor), r[7], r[8]}, true
}

func (w *World) houseOccupied(id int32) bool {
	r := w.houseRoom(id)
	if r == nil || r[1] == 0 || r[15] <= 0 {
		return false
	}
	if w.houseSaves[r[15]] != nil {
		return true
	}
	for c, list := range w.Objects.cells {
		if c.Map != 3 || c.Floor != r[15] {
			continue
		}
		for _, h := range list {
			o, ok := w.Objects.Get(h)
			if ok && (o.Fields[0] == 2 || o.Fields[0] == 3 || o.Fields[0] == 1 && w.NPC(h) == nil) {
				return true
			}
		}
	}
	return false
}

func (h *houseSign) deedSlot(l *character.Login) int {
	limit := int(l.State.ItemLimit)
	if limit > len(l.Items) {
		return -1
	}
	for i := 8; i < limit; i++ {
		if item := l.Items[i]; item != nil && item.Fields[0] == h.deed {
			return i
		}
	}
	return -1
}

func (w *World) HouseStatus(n *NPC, l *character.Login, now int64, duration int32) (resource.HouseContract, bool, bool) {
	h := n.house
	if h == nil {
		return resource.HouseContract{}, false, false
	}
	offer := h.canSign(now, duration) && h.deedSlot(l) >= 0
	return h.contract, offer, offer && w.houseOccupied(h.room)
}

func (w *World) SignHouse(n *NPC, p *Presence, l *character.Login, now int64, duration int32, notify func(NPCChange)) int {
	h := n.house
	if h == nil || w.NPC(n.Object) != n || !h.canSign(now, duration) || w.houseOccupied(h.room) {
		return -1
	}
	slot := h.deedSlot(l)
	if slot < 0 {
		return -1
	}
	actor, ok := w.players.Lookup(p.Actor)
	if !ok || w.byKey[actor.Key] != p || actor.Key.Registration != l.State.Registration || string(actor.Key.Account) != l.State.CDKey {
		return -1
	}
	for idx, handle := range p.Items {
		item, ok := w.items.Lookup(handle)
		if !ok || item.Owner != p.Actor || item.Bank || item.Pet != (Handle[OwnedPet]{}) || item.Slot != slot || item.Item != l.Items[slot] {
			continue
		}
		source := l.State.HouseID
		var migration houseMigration
		var previous *NPC
		if source != 0 {
			r := w.houseRoom(source)
			if r == nil || source == h.room {
				return -1
			}
			if r[1] != 0 {
				for _, entry := range w.npcs.entries {
					candidate := entry.value
					if candidate != nil && candidate.house != nil && candidate.house.owns(&l.State) {
						previous = candidate
						break
					}
				}
				if previous == nil || previous.State.WhichType != 45 || w.NPC(previous.Object) != previous {
					return -1
				}
			}
			if !w.planHouseMove(&migration, p, l, source, h.room) {
				return -1
			}
		}
		old, ok := w.Objects.Get(n.Object)
		if !ok || !w.Objects.Move(n.Object, h.cells[1]) {
			return -1
		}
		var prior *houseSign
		if previous != nil {
			prior = previous.house
			if !w.Objects.Move(previous.Object, prior.cells[0]) {
				w.Objects.Move(n.Object, old.Cell())
				return -1
			}
		}
		if !w.moveHouseContents(&migration) || !h.sign(&l.State, now, duration, prior) {
			w.rollbackHouse(&migration)
			if previous != nil {
				w.Objects.Move(previous.Object, prior.cells[prior.active])
			}
			w.Objects.Move(n.Object, old.Cell())
			return -1
		}
		l.Items[slot] = nil
		p.Items = slices.Delete(p.Items, idx, idx+1)
		w.items.Release(handle)
		if previous != nil {
			w.applySign(previous, prior)
		}
		w.applySign(n, h)
		w.commitHouse(&migration, l)
		if previous != nil {
			prior.refresh(previous.Object, notify)
		}
		h.refresh(n.Object, notify)
		return slot
	}
	return -1
}

func (h *houseSign) refresh(object Handle[Object], notify func(NPCChange)) {
	if notify == nil {
		return
	}
	old := 1 - h.active
	notify(NPCChange{Object: object, Cell: h.cells[old], Remove: true, Region: h.markers[old] < 100000})
	notify(NPCChange{Object: object, Cell: h.cells[h.active], Show: true, Region: h.markers[h.active] < 100000})
}

func (w *World) ExpireHouses(now int64, owner func(int32, resource.HouseContract) (*Presence, *character.Login, bool), exit func(int32, Cell), notify func(NPCChange)) {
	for _, slot := range w.npcs.entries {
		n := slot.value
		if n == nil || n.State.WhichType != 45 || n.Definition == nil || n.house == nil {
			continue
		}
		h := n.house
		if h.contract.Identifier == "" || int64(h.contract.Expires) > now || h.dir == "" {
			continue
		}
		if h.markers[0] < 100000 && w.markerCell(h.cells[0]) == nil || h.markers[1] < 100000 && w.markerCell(h.cells[1]) == nil {
			continue
		}
		p, l, ready := owner(h.room, h.contract)
		if !ready {
			continue
		}
		var a *character.State
		var migration houseMigration
		if l != nil {
			a = &l.State
			if p == nil || !h.owns(a) || !w.planHouseMove(&migration, p, l, h.room, 1) {
				continue
			}
		}
		old, ok := w.Objects.Get(n.Object)
		if !ok || !w.Objects.Move(n.Object, h.cells[0]) {
			continue
		}
		if !w.moveHouseContents(&migration) || !h.expire(a, now) {
			w.rollbackHouse(&migration)
			w.Objects.Move(n.Object, old.Cell())
			continue
		}
		if l != nil {
			w.commitHouse(&migration, l)
		}
		if r := w.houseRoom(h.room); r != nil && r[1] != 0 {
			to := Cell{r[3], r[4], r[5], r[6]}
			if room, ok := w.HouseInstance(h.room, 0); ok && w.Objects.contains(to) {
				exit(room.Floor, to)
			}
		}
		w.applySign(n, h)
		h.refresh(n.Object, notify)
	}
}

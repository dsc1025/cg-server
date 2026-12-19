package game

import (
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/resource"
	"strings"
)

func (w *World) GMRoomDestination(a *character.State, actor int) (Cell, bool) {
	r := w.houseRoom(a.HouseID)
	if r == nil || a.HouseID <= 0 {
		return Cell{}, false
	}
	floorRoom := r
	if r[1] == 1 && (r[17] >= 0 && int(r[17]) != actor || !w.houseContractAllows(a, r[0], 0, true)) {
		floorRoom = w.houseRoom(1)
		if floorRoom == nil {
			return Cell{}, false
		}
	}
	floor := int64(floorRoom[15])
	if floorRoom != r || r[1] != 1 {
		floor += int64(actor) + 1
	}
	if floor <= 0 || floor > int64(floorRoom[16]) {
		return Cell{}, false
	}
	return Cell{Map: 3, Floor: int32(floor), X: r[7], Y: r[8]}, true
}

func (w *World) SetGMRoom(p *Presence, l *character.Login, id, expires int32, messages map[int32]string) bool {
	r := w.houseRoom(id)
	if id <= 0 || r == nil {
		return false
	}
	a := &l.State
	actor, ok := w.players.Lookup(p.Actor)
	if !ok || w.byKey[actor.Key] != p || actor.Key.Registration != a.Registration || string(actor.Key.Account) != a.CDKey {
		return false
	}
	dest, valid := w.HouseInstance(id, p.Actor.Number())
	if a.HouseID != id {
		if !valid || !w.Objects.contains(dest) || w.HouseSaving(dest) || r[1] != 0 && (r[1] != 1 || !w.houseContractAllows(a, id, 0, true)) {
			return false
		}
		if src := w.houseRoom(a.HouseID); a.HouseID != 0 && src != nil {
			var m houseMigration
			if src[1] != 0 && !w.houseContractAllows(a, a.HouseID, 0, true) || !w.planHouseMove(&m, p, l, a.HouseID, id) {
				return false
			}
			if !w.moveHouseContents(&m) {
				w.rollbackHouse(&m)
				return false
			}
			w.commitHouse(&m, l)
		}
		a.HouseID = id
	}
	a.HouseLimit = expires
	msg := int32(1395)
	if r[1] == 1 {
		msg = 1397
	}
	if prefix, suffix, ok := strings.Cut(messages[msg], "%s"); ok && valid {
		name := prefix + a.Name + suffix
		if len(name) < 64 {
			w.Objects.data.FindMap(resource.Location{Group: 3, Floor: uint32(dest.Floor)}).Name = name
		}
	}
	return true
}

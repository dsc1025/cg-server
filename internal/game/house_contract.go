package game

import (
	"math"
	"strconv"
	"strings"

	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/resource"
)

func (h *houseSign) owns(a *character.State) bool {
	c := h.contract
	return c.Identifier != "" && h.room == a.HouseID && c.Account == a.CDKey && c.Registration == a.Registration
}

func (w *World) HouseEntryAllowed(a *character.State, room int32, now int64) bool {
	if room != a.HouseID || int64(a.HouseLimit) <= now {
		return false
	}
	return w.houseContractAllows(a, room, now, false)
}

func (w *World) houseContractAllows(a *character.State, room int32, now int64, allowExpired bool) bool {
	managed := false
	for _, slot := range w.npcs.entries {
		n := slot.value
		if n == nil || n.house == nil || n.house.room != room {
			continue
		}
		managed = true
		c := n.house.contract
		if c.Identifier != "" && c.Account == a.CDKey && c.Registration == a.Registration && (allowExpired || int64(c.Expires) > now) {
			return true
		}
	}
	return !managed
}

func (h *houseSign) store(c resource.HouseContract) bool {
	cell := h.cells[1]
	if c.Store(h.dir, int(cell.Floor), int(cell.X), int(cell.Y)) != nil {
		return false
	}
	h.contract = c
	return true
}

func (h *houseSign) canSign(a *character.State, now int64, duration int32) bool {
	return h.dir != "" && duration > 0 && now >= 0 && now <= math.MaxInt32-int64(duration) && h.contract.Identifier == "" && int64(a.HouseLimit) <= now
}

func (h *houseSign) sign(a *character.State, now int64, duration int32) bool {
	if !h.canSign(a, now, duration) {
		return false
	}
	c := resource.HouseContract{Account: a.CDKey, Registration: a.Registration, Character: a.Name, Identifier: a.CDKey + "_" + strconv.FormatInt(now, 10), Expires: int32(now) + duration}
	if !h.store(c) {
		return false
	}
	a.HouseID, a.HouseLimit = h.room, c.Expires
	h.active = 1
	return true
}

func (h *houseSign) expire(a *character.State, now int64) bool {
	if h.contract.Identifier == "" || int64(h.contract.Expires) > now || a != nil && !h.owns(a) {
		return false
	}
	cell := h.cells[1]
	if resource.RemoveContract(h.dir, int(cell.Floor), int(cell.X), int(cell.Y)) != nil {
		return false
	}
	if a != nil {
		a.HouseID, a.HouseLimit = 1, 0
	}
	h.contract = resource.HouseContract{}
	h.active = 0
	return true
}

func (w *World) SetHouseLimit(a *character.State, now int64, text string) bool {
	base, unit := now, int64(86400)
	if len(text) > 0 && (text[0] == '+' || text[0] == '-') {
		base = int64(a.HouseLimit)
		if text[0] == '-' {
			unit = -unit
		}
		text = text[1:]
	}
	days, err := strconv.ParseUint(strings.TrimPrefix(text, "+"), 10, 31)
	if err != nil {
		return false
	}
	expires := base + int64(days)*unit
	if expires < 0 || expires > math.MaxInt32 {
		return false
	}
	if w.npcs != nil {
		for _, slot := range w.npcs.entries {
			n := slot.value
			if n == nil || n.house == nil || !n.house.owns(a) {
				continue
			}
			c := n.house.contract
			c.Expires = int32(expires)
			if !n.house.store(c) {
				return false
			}
			break
		}
	}
	a.HouseLimit = int32(expires)
	return true
}

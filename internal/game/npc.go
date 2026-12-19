package game

import (
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/config"
	"github.com/dsc1025/cg-server/internal/resource"
	"time"
)

type NPC struct {
	Definition    *resource.NPC
	State         character.State
	Object        Handle[Object]
	Stock         []Handle[OwnedItem]
	Origins       [2]uint32
	Enabled       bool
	Warp          [14]int32
	Mine          *MineMaster
	house         *houseSign
	respawn       *npcRespawn
	dungeonMarker *uint16
	index         int
}

func (w *World) Product(n *NPC, slot int) *character.Item {
	if n == nil || slot < 0 || slot >= len(n.Stock) || w.NPC(n.Object) != n {
		return nil
	}
	item, ok := w.items.Lookup(n.Stock[slot])
	if !ok {
		return nil
	}
	return item.Item
}

type npcSpawn struct {
	last    uint32
	count   int32
	expired bool
}

type NPCFactory struct {
	HouseDirectory string
	Messages       map[int32]string
	Config         config.Primary
	Roll           resource.Random
}

func (w *World) NPC(h Handle[Object]) *NPC {
	obj, ok := w.Objects.Get(h)
	if !ok || obj.Fields[0] != 1 {
		return nil
	}
	i := int(obj.Fields[1]) - w.npcs.base
	if i < 0 || i >= len(w.npcs.entries) {
		return nil
	}
	n := w.npcs.entries[i].value
	if n == nil || n.Object != h {
		return nil
	}
	return n
}

func (w *World) VisitFloorNPCs(group, floor int32, visit func(*NPC) bool) {
	for _, slot := range w.npcs.entries {
		n := slot.value
		if n != nil && n.State.MapID == group && n.State.Floor == floor && w.NPC(n.Object) == n && !visit(n) {
			return
		}
	}
}

func (w *World) HasNPCDefinition(n *NPC) bool {
	return n != nil && n.Definition != nil && uint(n.index) < uint(len(w.Objects.data.NPCs)) && uint(n.index) < uint(len(w.npcSpawns)) && w.npcSpawns[n.index].count > 0
}

func (w *World) ReleaseNPC(h Handle[Object]) bool {
	n := w.NPC(h)
	if n == nil {
		return false
	}
	obj, _ := w.Objects.Get(h)
	number := int(obj.Fields[1])
	slot := w.npcs.entries[number-w.npcs.base]
	if !w.Objects.Remove(h) {
		return false
	}
	if n.dungeonMarker != nil {
		if p := w.markerCell(obj.Cell()); p != nil && *p == uint16(n.Definition.Fields[18]) {
			*p = *n.dungeonMarker
		}
	}
	for _, item := range n.Stock {
		w.items.Release(item)
	}
	w.npcSpawns[n.index].count--
	return w.npcs.Release(Handle[NPC]{number, slot.generation, w.npcs})
}

func (w *World) SpawnNPCs(at time.Time, phased bool, factory NPCFactory) int {
	defs := w.Objects.data.NPCs
	for len(w.npcSpawns) < len(defs) {
		w.npcSpawns = append(w.npcSpawns, npcSpawn{})
	}
	start := time.Now()
	i, attempts, spawned := 0, 0, 0
	if phased && w.npcCursor < len(defs) {
		i = w.npcCursor
	}
	now := uint32(at.UnixMicro())
	for scanned := range len(defs) {
		if phased && (attempts >= 500 || scanned != 0 && scanned%16 == 0 && time.Since(start) >= 5*time.Millisecond) {
			break
		}
		index := i
		i = (i + 1) % len(defs)
		if phased {
			w.npcCursor = i
		}
		d, state := &defs[index], &w.npcSpawns[index]
		kind := d.FixedKind()
		if state.expired || kind == 0 || d.Fields[19] < 0 || state.count >= d.Fields[20] {
			continue
		}
		if state.count > 0 {
			for _, entry := range w.npcs.entries {
				n := entry.value
				if n == nil || n.index != index {
					continue
				}
				o, ok := w.Objects.Get(n.Object)
				if !ok || w.NPC(n.Object) != n || o.Cell() != (Cell{n.State.MapID, n.State.Floor, n.State.X, n.State.Y}) {
					return -1
				}
			}
		}
		if now-state.last <= uint32(d.Fields[19])*1000 {
			continue
		}
		state.last = now
		attempts++
		if w.spawnNPC(index, kind, uint32(at.Unix()), factory) {
			spawned++
		}
	}
	return spawned
}

func npcEnabled(mask int32, now uint32) bool {
	if mask < 1 || mask > 14 {
		return true
	}
	return mask&(1<<NPCPhase(now)) != 0
}

func NPCPhase(now uint32) int32 {
	t := (now + 0xc517fa19) % 0x278d00 % 0x34bc0 % 0x1c20
	switch {
	case t < 1200 || t >= 5700:
		return 3
	case t < 2100:
		return 0
	case t < 4800:
		return 1
	default:
		return 2
	}
}

func (w *World) spawnNPC(index int, kind int32, now uint32, factory NPCFactory) bool {
	d := &w.Objects.data.NPCs[index]
	f := &d.Fields
	pool := w.npcs
	next := len(pool.entries)
	if next == pool.limit {
		if len(pool.free) == 0 {
			return false
		}
		next = pool.free[0]
	}
	s := character.State{WhichType: kind, MapID: f[5], Floor: f[6], X: f[7], Y: f[8], Dir: f[17], BaseImageNumber: f[18], BaseBaseImageNumber: f[18], Name: d.DisplayName()}
	var event int32
	enabled := true
	var sign *houseSign
	var args [14]int32
	switch kind {
	case 7:
		args = [14]int32{-1, -1, -1, -1}
		d.Arguments(args[:])
		if !w.Objects.contains(Cell{args[0], args[1], args[2], args[3]}) ||
			args[9] != 0 && !w.Objects.contains(Cell{args[8], args[9], args[10], args[11]}) {
			return false
		}
		enabled = npcEnabled(args[4], now)
		if enabled {
			event = 3
		}
	case 25, 29:
		if kind == 29 {
			s.Dir &= 7
		}
		enabled = npcEnabled(f[21], now)
		if !enabled {
			s.BaseImageNumber, s.BaseBaseImageNumber = 0, 0
		}
	case 40:
		var mode [1]int32
		d.Arguments(mode[:])
		if mode[0] == 1 || mode[0] == 3 {
			event = 2
		}
	case 45:
		sign = w.houseSign(d.Argument, now, factory.HouseDirectory)
		if sign == nil {
			return false
		}
	case 46:
		event = 11
	}
	h, ok := w.Objects.Add(Object{Fields: [12]int32{1, int32(pool.base + next), s.MapID, s.X, s.Y, s.Floor}})
	if !ok {
		return false
	}
	definition := *d
	a, _ := pool.Acquire(NPC{Definition: &definition, State: s, Object: h, Enabled: enabled, index: index})
	n, _ := pool.Lookup(a)
	w.npcSpawns[index].count++
	switch kind {
	case 7:
		n.Warp, n.Origins[0] = args, now
		if f[18] >= 1000 && f[18] < 100000 {
			if f[0] == 1 {
				if p := w.markerCell(Cell{s.MapID, s.Floor, s.X, s.Y}); p != nil {
					old := *p
					n.dungeonMarker = &old
				}
			}
			if !w.setNPCMarker(Cell{s.MapID, s.Floor, s.X, s.Y}, f[18]) {
				w.ReleaseNPC(h)
				return false
			}
			n.State.BaseImageNumber, n.State.BaseBaseImageNumber = 0, 0
		}
	case 25:
		if !w.stockShop(n, factory, int32(now)) {
			w.ReleaseNPC(h)
			return false
		}
	case 29:
		n.Origins = [2]uint32{now, now}
	case 44:
		n.Mine = newMineMaster(d, factory.Messages)
		n.Origins[0] = now
	case 45:
		if !w.placeSign(n, sign) {
			w.ReleaseNPC(h)
			return false
		}
	}
	return w.Objects.SetAppearance(h, Appearance{NPC: &n.State, Event: event})
}

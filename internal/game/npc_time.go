package game

type npcRespawn struct {
	at, image int32
}

type NPCChange struct {
	Object Handle[Object]
	Cell   Cell
	Remove bool
	Show   bool
	Region bool
}

func (w *World) HideNPC(h Handle[Object], now, minutes, mode int32) (NPCChange, bool) {
	n := w.NPC(h)
	if n == nil || n.respawn != nil || minutes <= 0 || n.State.WhichType != 29 && n.State.WhichType != 40 {
		return NPCChange{}, false
	}
	obj, _ := w.Objects.Get(h)
	change := NPCChange{Object: h, Cell: obj.Cell(), Remove: true}
	n.respawn = &npcRespawn{now + minutes*60, n.State.BaseImageNumber}
	n.State.BaseImageNumber, n.State.BaseBaseImageNumber = 0, 0
	if n.State.WhichType == 40 && (mode == 1 || mode == 3) {
		a := w.Objects.Appearance(h)
		a.Event = 5
		w.Objects.SetAppearance(h, a)
		change.Region = true
	}
	return change, true
}

func (w *World) TickNPCs(now uint32, notify func(NPCChange)) {
	for i := range w.npcs.entries {
		n := w.npcs.entries[i].value
		if n == nil || n.Definition == nil {
			continue
		}
		h := n.Object
		s := &n.State
		change := NPCChange{Object: h, Cell: Cell{s.MapID, s.Floor, s.X, s.Y}}
		switch {
		case n.index >= len(w.Objects.data.NPCs) || w.Objects.data.NPCs[n.index] != *n.Definition:
			change.Remove, change.Region = true, w.Objects.Appearance(h).Event != 0
			w.ReleaseNPC(h)
		case s.WhichType == 44:
			w.tickMine(n, now, notify)
			continue
		case s.WhichType == 7:
			if now-n.Origins[0] < 60 {
				continue
			}
			n.Origins[0] = now
			if n.Warp[12] != 0 && n.Warp[12] <= int32(now) {
				change.Remove, change.Region = true, n.Enabled
				w.npcSpawns[n.index].expired = true
				w.ReleaseNPC(h)
			} else {
				enabled := npcEnabled(n.Warp[4], now)
				if enabled == n.Enabled {
					continue
				}
				n.Enabled = enabled
				a := w.Objects.Appearance(h)
				a.Event = 0
				if enabled {
					a.Event = 3
				}
				w.Objects.SetAppearance(h, a)
				change.Region = true
			}
		case n.respawn != nil:
			if n.respawn.at > int32(now) {
				continue
			}
			s.BaseImageNumber, s.BaseBaseImageNumber = n.respawn.image, n.respawn.image
			n.respawn = nil
			if a := w.Objects.Appearance(h); s.WhichType == 40 && a.Event == 5 {
				a.Event = 2
				w.Objects.SetAppearance(h, a)
				change.Region = true
			}
			change.Show = true
		case s.WhichType == 29 || s.WhichType == 25:
			enabled := npcEnabled(n.Definition.Fields[21], now)
			if enabled == n.Enabled {
				continue
			}
			n.Enabled = enabled
			image := int32(0)
			if enabled {
				image = n.Definition.Fields[18]
				if s.WhichType == 29 {
					s.ForcePoint = 0
				}
			}
			s.BaseImageNumber, s.BaseBaseImageNumber = image, image
			change.Show, change.Remove = enabled, !enabled
		default:
			continue
		}
		notify(change)
	}
}

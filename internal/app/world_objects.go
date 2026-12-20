package app

import (
	"fmt"
	"github.com/dsc1025/cg-server/internal/game"
	"github.com/dsc1025/cg-server/internal/protocol"
)

func (s *server) headEffects(effects [3]int32) (string, int) {
	extra := ""
	flags := 0
	if s.cfg.primary.Integer("useheadcoverlist", 0) == 2 {
		for _, id := range effects {
			if id > 0 {
				extra += fmt.Sprintf("|%d|%d", s.cfg.data.Appearance.Gear[id], id)
				flags = 17
			}
		}
		extra += "|EF"
	} else if effects[0] > 0 {
		extra = fmt.Sprintf("|%d", effects[0])
		flags = 1
	}

	return extra, flags
}
func (s *server) objectRecord(h game.Handle[game.Object]) (string, error) {
	o, ok := s.world.Objects.Get(h)
	if !ok {
		return "", nil
	}
	view := s.world.Objects.Appearance(h)
	if view.Hidden {
		return "", nil
	}
	n, x, y := protocol.Number(int32(h.Number())), o.Fields[3], o.Fields[4]
	var r string
	switch o.Fields[0] {
	case 1:
		var kind, dir, image, level, color int32
		var name, title, extra string
		var flags int
		if npc := view.NPC; npc != nil {
			if npc.BaseImageNumber == 0 && npc.WhichType != 45 {
				return "", nil
			}
			kind, dir, image, name = 1, npc.Dir, npc.BaseImageNumber, npc.Name
		} else if p := view.Pet; p != nil && p.Fields[0] == 3 {
			f := p.Fields
			kind, dir, image, level, color, name, title = 3, f[7], f[1], f[8], f[44], p.Text[0], p.Text[1]
			var ids [8]int32
			var enabled [8]bool
			for i, item := range p.Equipment {
				if item != nil {
					ids[i], enabled[i] = item.Fields[0], item.Enabled
				}
			}
			extra, flags = s.headEffects(s.cfg.data.Appearance.Effects(int(s.cfg.primary.Integer("useheadcoverlist", 0)), ids, enabled))
		} else {
			return "", nil
		}
		r = fmt.Sprintf("%d|%s|%d|%d|%d|%d|%d|%d|%s|%s|0|0|0||0|0|%d%s", kind, n, x, y, dir, image, level, color, prepared(name, 255), prepared(title+"||", 255), flags, extra)
	case 2:
		i := view.Item
		if i == nil || i.Fields[4]&4 != 0 {
			return "", nil
		}
		f := &i.Fields
		name, flags, qty := i.Text[0], 0, f[9]
		if f[63] != 0 {
			name = i.Text[1]
		}
		if i.Text[2] != "" {
			flags = 1
			if f[4]&1 != 0 {
				flags = 5
				if f[63] != 0 {
					name = i.Text[2]
				}
			}
		} else if f[64] != 0 {
			flags = 4
		}
		if f[10] == 1 {
			qty = 0
		}
		r = fmt.Sprintf("%s|%d|%d|%d|%d|%s|%d", n, x, y, i.DisplayImage(), flags, name, qty)
	case 3:
		r = fmt.Sprintf("%s|%d|%d|%d", n, x, y, o.Fields[1])
	}
	if len(r) >= 512 {
		return "", protocol.ErrFrame
	}
	return r, nil
}

func (s *server) stepPet(h game.Handle[game.Object], dir int, blockedSpeed int32) int {
	o, ok := s.world.Objects.Get(h)
	a := s.world.Objects.Appearance(h)
	if !ok || a.Pet == nil || a.Pet.Fields[0] != 3 {
		return 1
	}
	f := &a.Pet.Fields
	old := o.Cell()
	if old != (game.Cell{Map: f[3], Floor: f[4], X: f[5], Y: f[6]}) {
		return -1
	}
	dir &= 7
	c := old
	c.X += offsets[dir][0]
	c.Y += offsets[dir][1]
	if !s.contains(c) {
		return 2
	}
	loc := point(c).Location
	blocked, _, _ := s.stepObjects(c)
	result, speed := 0, int32(100)
	if blocked || !s.cfg.data.CanStep(loc, int(old.X), int(old.Y), dir) {
		result, speed, c = 6, blockedSpeed, old
	} else {
		if !s.world.Objects.Move(h, c) {
			return -1
		}
		f[5], f[6] = c.X, c.Y
		f[72]++
	}
	f[7] = int32(dir)
	if a.Hidden {
		return result
	}
	var before game.Recipient
	before.Scene.Map, before.Scene.Floor, before.Scene.Generation = old.Map, old.Floor, uint64(uint32(s.cfg.data.FindMap(loc).Sequence))
	before.X, before.Y = old.X, old.Y
	after := before
	after.X, after.Y = c.X, c.Y
	s.watchArea(c, nil, nil, 1)
	n := int32(h.Number())
	motion := fmt.Sprintf("%s|%d|%d|1|%d|%d", protocol.Number(n), c.X, c.Y, dir, speed)
	s.viewers(after, false, func(q *link, _ *player) {
		if !inView(before, q.recipient, false) {
			rec, err := s.objectRecord(h)
			if err != nil {
				q.entry.Closing = true
				return
			}
			s.sendSelection(q, []byte(textPacket("nsY", rec)))
		}
		if !q.batch.Motion(motion) {
			q.entry.Closing = true
		}
	})
	s.viewers(before, false, func(q *link, _ *player) {
		if !inView(after, q.recipient, false) {
			s.sendRemoval(q, int(n))
		}
	})
	return result
}

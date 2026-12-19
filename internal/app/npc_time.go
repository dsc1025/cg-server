package app

import (
	"github.com/dsc1025/cg-server/internal/game"
	"github.com/dsc1025/cg-server/internal/session"
)

func (s *server) tickNPCs(t game.Tick) error {
	s.world.TickNPCs(uint32(t.Game.Unix()), s.npcChange)
	return nil
}

func (s *server) npcChange(change game.NPCChange) {
	c := change.Cell
	m := s.cfg.data.FindMap(point(c).Location)
	if m == nil {
		return
	}
	scene := session.Scene{Map: c.Map, Floor: c.Floor, Generation: uint64(uint32(m.Sequence))}
	var region, record string
	if change.Region {
		if r, err := s.region([6]int32{c.Map, c.Floor, c.X, c.Y, c.X + 1, c.Y + 1}); err == nil {
			region = r.packet()
		}
	}
	if change.Show {
		if rec, err := s.objectRecord(change.Object); err == nil && rec != "" {
			record = textPacket("nsY", rec)
		}
	}
	for _, slot := range s.slots {
		p := s.links[slot]
		v := s.observer(p)
		if v == nil || p.recipient.Scene != scene {
			continue
		}
		if change.Remove && v.dialogue.object == change.Object {
			if p.entry.HasWindow(int32(change.Object.Number()), v.dialogue.sequence) {
				p.entry.CloseWindow()
			}
			v.dialogue = npcDialogue{}
		}
		dx, dy := p.recipient.X-c.X, p.recipient.Y-c.Y
		if dx < -13 || dx > 13 || dy < -13 || dy > 13 {
			continue
		}
		data := region
		if dx >= -11 && dx <= 11 && dy >= -11 && dy <= 11 {
			if change.Remove {
				data = Numbers("uSB", int32(change.Object.Number())) + data
			}
			data += record
		}
		if data != "" {
			s.sendSelection(p, []byte(data))
		}
	}
}

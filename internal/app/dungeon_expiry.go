package app

import (
	"fmt"
	"time"

	"github.com/dsc1025/cg-server/internal/game"
	"github.com/dsc1025/cg-server/internal/resource"
)

func (s *server) dungeonNotice(p *link, id int32, name string) {
	if msg := s.cfg.messages[id]; msg != "" {
		if text := fmt.Sprintf(msg, name); len(text) < 256 {
			s.sendSelection(p, []byte(textPacket("Zd", text)))
		}
	}
}

func (s *server) expireDungeons(now time.Time) bool {
	return s.processDungeonExpiry(now, false)
}

func (s *server) processDungeonExpiry(now time.Time, deferBusy bool) bool {
	d := s.cfg.data
	if d.Dungeons == nil {
		return true
	}
	due := d.Dungeons.DueEntries(int32(now.Unix()), func(e resource.DungeonLifetime) {
		for _, slot := range s.slots {
			p := s.links[slot]
			if s.observer(p) != nil && d.DungeonMatches(point(cell(p)).Location, e.DungeonKey) {
				s.dungeonNotice(p, 1392, e.Name)
			}
		}
	})
	busy := make(map[resource.DungeonKey]bool)
	if deferBusy && len(due) > 0 {
		for _, slot := range s.slots {
			p := s.links[slot]
			if p == nil || p.recipient.Scene.Map != 1 {
				continue
			}
			if v := s.observer(p); v != nil && !v.walk.busy && !v.walk.battle {
				continue
			}
			if m := d.FindMap(point(cell(p)).Location); m != nil {
				busy[resource.DungeonKey{Config: m.DungeonID, Sequence: m.Sequence}] = true
			}
		}
	}
	for _, e := range due {
		if busy[e.DungeonKey] {
			continue
		}
		if !s.closeDungeon(e, now) {
			return false
		}
	}
	return true
}

func (s *server) closeDungeon(e *resource.DungeonLifetime, now time.Time) bool {
	if e == nil || s.cfg.data.Dungeons.Lifetime(e.DungeonKey) != e || !s.clearDungeon(e, now) || !s.cfg.data.ReleaseDungeon(e, s.dungeonSlots) {
		return false
	}
	s.syncBoxes(s.cfg.setup.Numbers["itemboxentrynum"])
	return true
}

func (s *server) clearDungeon(e *resource.DungeonLifetime, now time.Time) bool {
	d, w := s.cfg.data, s.world
	inside := func(h game.Handle[game.Object]) bool {
		o, ok := w.Objects.Get(h)
		return ok && d.DungeonMatches(point(o.Cell()).Location, e.DungeonKey)
	}
	release := func(h game.Handle[game.Object]) bool {
		if !w.ReleaseGround(h) {
			return false
		}
		s.boxes.remove(h)
		return true
	}
	for _, h := range w.GroundObjects() {
		if o, ok := w.Objects.Get(h); ok && o.Fields[0] != 1 && inside(h) && !release(h) {
			return false
		}
	}
	for _, slot := range s.slots {
		p := s.links[slot]
		if p == nil || !d.DungeonMatches(point(cell(p)).Location, e.DungeonKey) {
			continue
		}
		if s.observer(p) == nil || d.FindMap(e.Exit.Location) == nil {
			return false
		}
		if e.Flag > 0 {
			s.sendSelection(p, []byte(Numbers("wiB", e.Flag)))
		}
		s.dungeonNotice(p, 1391, e.Name)
		if !s.transferPlayers(p, e.Exit, now, false, nil) || point(cell(p)) != e.Exit {
			return false
		}
	}
	for _, slot := range s.slots {
		p := s.links[slot]
		v := s.observer(p)
		if v == nil {
			continue
		}
		for i, h := range v.presence.FieldPets {
			if !inside(h) {
				continue
			}
			s.recallPet(v, i)
			packet, err := s.petSlotPackets(inventoryView{s.cfg, &v.login, int32(now.Unix())}, i, false)
			if err != nil {
				return false
			}
			s.sendSelection(p, []byte(packet))
		}
	}
	for _, h := range w.GroundObjects() {
		if inside(h) && !release(h) {
			return false
		}
	}
	for i := range s.petMail {
		m := &s.petMail[i]
		if inside(m.object) {
			s.centerMail(m, int32(now.Unix()))
			if inside(m.object) {
				return false
			}
		}
	}
	return w.ReleaseDungeonNPCs(e.DungeonKey, s.npcChange) && w.DungeonEmpty(e.DungeonKey)
}

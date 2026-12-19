package app

import (
	"fmt"
	"time"

	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/game"
)

func (s *server) useEscapeItem(p *link, v *player, slot int, now int32) bool {
	item := v.login.Items[slot]
	name := item.Text[1]
	if item.Fields[9] > 1 {
		item.Fields[9]--
	} else if !s.world.EditAssets(v.presence, &v.login, func(l *character.Login) bool { l.Items[slot] = nil; return true }) {
		return false
	}
	view := inventoryView{s.cfg, &v.login, now}
	s.sendSelection(p, []byte(textPacket("Zd", fmt.Sprintf(s.cfg.messages[352], name))+view.slots(v.inventoryPage, slot)))
	return !p.entry.Closing
}

func (s *server) consumeEncounterItems(p *link, name string, now time.Time) bool {
	v := s.observer(p)
	if v == nil {
		return false
	}
	if v.walk.follower {
		return true
	}
	peers := s.partyPeers(p, v)
	used := false
	for _, q := range peers {
		u := s.observer(q)
		if u == nil {
			continue
		}
		for slot := 8; slot < len(u.login.Items); slot++ {
			item := u.login.Items[slot]
			if item == nil || item.Fields[45] != 14 {
				continue
			}
			if item.Fields[63] == 0 {
				s.sendSelection(q, []byte(chatPacket(-1, "P|"+prepared(s.cfg.messages[754], 1023), 0, 0)))
				continue
			}
			if item.Fields[65] <= 1 {
				if !s.world.EditAssets(u.presence, &u.login, func(l *character.Login) bool { l.Items[slot] = nil; return true }) {
					return false
				}
			} else {
				item.Fields[65]--
			}
			view := inventoryView{s.cfg, &u.login, int32(now.Unix())}
			if packet := view.slots(u.inventoryPage, slot); packet != "" {
				s.sendSelection(q, []byte(packet))
			}
			used = true
			break
		}
	}
	if used {
		packet := []byte(textPacket("Zd", fmt.Sprintf(s.cfg.messages[755], name)))
		for _, q := range peers {
			if q != nil {
				s.sendSelection(q, packet)
			}
		}
	}
	return true
}

func (s *server) waveEntry(p *link, b *game.BattleRuntime, now time.Time, next bool) game.WaveEntry {
	entry := game.WaveEntry{Next: next, LevelOne: func(name string) bool { return s.consumeEncounterItems(p, name, now) }}
	if !next {
		entry.Entered = func(a *game.BattleActor) bool {
			v := s.observer(p)
			if v == nil {
				return false
			}
			image, floor := a.Enemy.Image, v.login.State.Floor
			if uint32(image)-0x18e16 < 4 || image == 0x18db2 && floor == 0x2b18 || image == 0x1a589 && floor == 0xc79c {
				scene, ok := s.battleBackground(v, 6)
				if !ok {
					return false
				}
				b.Category, b.Resource, b.Presentation = 6, b.Presentation, scene
			}
			if image == 0x2766 {
				a.ActionFlags |= 0x40
			}
			return true
		}
	}
	return entry
}

func (s *server) avoidEncounter(v *player, kind int, minimum, maximum int32) int {
	if kind != 0 || v.area.Override8A4 <= 0 {
		return 0
	}
	option := s.cfg.primary.Integer("checkTohelosLevel", 1)
	if option != 0 && option != 2 && (max(1, minimum-5)+1)>>1 < maximum {
		return 0
	}
	n := int32(s.itemRoll(1, 100))
	if n < 1 || n > 100 {
		return -1
	}
	if option == 2 {
		scaled := float64(n) * float64(maximum) / float64(minimum)
		n = 100
		if scaled < 100 {
			n = int32(scaled)
		}
	}
	if n <= v.area.Override89C {
		return 11
	}
	return 0
}

func (s *server) createEncounter(p *link, req game.EncounterRequest, now time.Time) (battleHandle, int) {
	if req.Kind < 0 || req.Kind > 4 || req.Kind == 1 && (req.IDs == nil || len(req.IDs) > 16) {
		return battleHandle{}, -1
	}
	h, code := s.prepareEncounter(p, now)
	if code != 0 {
		return battleHandle{}, code
	}
	b, _ := s.world.Battle(h)
	v := s.observer(p)
	minimum := v.login.State.Level
	for _, q := range s.partyPeers(p, v) {
		if member := s.observer(q); member != nil {
			minimum = min(minimum, member.login.State.Level)
		}
	}
	wave, code := s.prepareFirstWave(h, req)
	if code == 0 {
		result, status := s.world.SpawnWave(h, s.petFactory, wave, now, s.waveEntry(p, b, now, false))
		code = status
		if status >= 0 {
			avoided := s.avoidEncounter(v, req.Kind, minimum, result.MaximumLevel)
			switch {
			case avoided < 0:
				code = -1
			case result.Count == 0:
				code = 8
			case avoided != 0:
				code = avoided
			}
		}
	}
	if b.Category >= 4 && b.Category <= 6 {
		b.SkillFlags |= 4
	}
	if code == 0 && !s.sendBattleModes(h) {
		code = -1
	}
	if code != 0 {
		scene := b.Presentation
		s.releaseBattle(h)
		if s.observer(p) != nil {
			s.sendSelection(p, []byte(Numbers("dAgg", 0, int32(scene))))
		}
		return battleHandle{}, code
	}
	return h, 0
}

func (s *server) nextBattleWave(h battleHandle, now time.Time) int {
	b, ok := s.world.Battle(h)
	if !ok {
		return -1
	}
	p, _ := s.battlePlayer(h, b.Entry(b.Initiator))
	if p == nil {
		return -1
	}
	f, status := b.NextFormation(s.cfg.data)
	if status != 1 {
		return status
	}
	_, code := s.world.SpawnWave(h, s.petFactory, f, now, s.waveEntry(p, b, now, true))
	if code < 0 {
		return -1
	}
	return 1
}

func (s *server) sendBattleModes(h battleHandle) bool {
	b, ok := s.world.Battle(h)
	if !ok {
		return false
	}
	category := b.Category
	if b.Type == 2 || b.Type == 3 {
		category = b.Type
	}
	if b.Type == 2 {
		_, v := s.battlePlayer(h, b.Entry(b.Initiator))
		if _, ok := s.battleBackground(v, 2); !ok {
			return false
		}
	}
	for side := range b.Roster {
		for i := 0; i < 5; i++ {
			e := &b.Roster[side][i]
			p, v := s.battlePlayer(h, e)
			if p == nil {
				continue
			}
			mode, scene := category, b.Presentation
			if b.Type == 1 && e.Actor.Number == b.Initiator {
				if b.AccountingMode != 0 {
					mode = 7
				}
			} else {
				scene, ok = s.battleBackground(v, category)
				if !ok {
					return false
				}
			}
			s.sendSelection(p, []byte(Numbers("dAgg", int32(mode), int32(scene))))
			if p.entry.Closing {
				return false
			}
		}
	}
	return true
}

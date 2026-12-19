package app

import (
	"time"

	"github.com/dsc1025/cg-server/internal/config"
	"github.com/dsc1025/cg-server/internal/game"
	"github.com/dsc1025/cg-server/internal/resource"
)

func (s *server) duelPolicy() (resource.DuelPolicy, bool) {
	cfg := s.cfg.primary
	if cfg == nil {
		cfg = config.Primary{}
	}
	return resource.ParseDuelPolicy(int(cfg.Integer("duelmapopt", 1)), cfg.Text("duelmap", "1401,33221,43131,59545,59553", 4096))
}

func battlePoint(v *player) resource.Point {
	a := &v.login.State
	return resource.Point{Location: resource.Location{Group: int(a.MapID), Floor: uint32(a.Floor)}, X: int(a.X), Y: int(a.Y)}
}

func (s *server) battleTrial(p *link, v *player) bool {
	for _, id := range s.partyIDs(p, v) {
		if member := s.saves.players[id]; member != nil && member.trial < 7 {
			return false
		}
	}
	return true
}

func (s *server) enterBattleParty(h battleHandle, p *link, side int) int {
	v := s.observer(p)
	if v == nil {
		return 6
	}
	for i, q := range s.partyPeers(p, v) {
		if i != 0 {
			member := s.observer(q)
			if member == nil || member.walk.battle {
				continue
			}
		}
		if code := s.joinBattle(h, q, side); code != 0 {
			return code
		}
	}
	return 0
}

func (s *server) prepareEncounter(p *link, now time.Time) (battleHandle, int) {
	v := s.observer(p)
	if v == nil {
		return battleHandle{}, 6
	}
	if v.walk.battle {
		return battleHandle{}, 9
	}
	v.login.State.DataFlags1 &^= 1
	h, ok := s.reserveBattle(p, 1, now)
	if !ok {
		return battleHandle{}, 1
	}
	b, _ := s.world.Battle(h)
	if m := s.cfg.data.FindMap(battlePoint(v).Location); m != nil && (m.Extension != nil || s.battleTrial(p, v)) {
		b.SkillFlags |= 0x10
	}
	if code := s.enterBattleParty(h, p, 0); code != 0 {
		s.releaseBattle(h)
		return battleHandle{}, code
	}
	return h, 0
}

func (s *server) prepareFirstWave(h battleHandle, req game.EncounterRequest) (resource.EncounterFormation, int) {
	b, ok := s.world.Battle(h)
	if !ok {
		return resource.EncounterFormation{}, -1
	}
	_, v := s.battlePlayer(h, b.Entry(b.Initiator))
	if v == nil {
		return resource.EncounterFormation{}, -1
	}
	wave, category := b.FirstFormation(s.cfg.data, battlePoint(v), req)
	if category < 0 || !s.encounterBackground(h, category) {
		return wave, -1
	}
	if !wave.Available {
		return wave, 8
	}
	if !wave.DrawPositions(s.itemRoll) {
		return wave, -1
	}
	return wave, 0
}

func (s *server) encounterBackground(h battleHandle, category int) bool {
	b, ok := s.world.Battle(h)
	if !ok || b.Type != 1 {
		return false
	}
	_, v := s.battlePlayer(h, b.Entry(b.Initiator))
	scene, ok := s.battleBackground(v, category)
	if ok {
		b.Resource, b.Presentation, b.Category = scene, scene, category
	}
	return ok
}

func (s *server) battleBackground(v *player, category int) (uint32, bool) {
	policy, ok := s.duelPolicy()
	if !ok || v == nil {
		return 0, false
	}
	loc := battlePoint(v).Location
	maps := s.cfg.data.Maps
	if s.cfg.data.FindMap(loc) == nil {
		maps = nil
	}
	return maps.Background(loc, category, int(v.trial), policy, s.itemRoll)
}

func (s *server) prepareDuel(p, q *link, now time.Time) (battleHandle, int) {
	v, u := s.observer(p), s.observer(q)
	if v == nil || u == nil {
		return battleHandle{}, -1
	}
	if v.walk.battle || u.walk.battle {
		return battleHandle{}, 9
	}
	at := battlePoint(v)
	scene, ok := s.cfg.data.DuelScene(at, s.itemRoll)
	if !ok {
		return battleHandle{}, -1
	}
	left, right := s.partyIDs(p, v), s.partyIDs(q, u)
	if len(left) > 1 && left[0] == right[0] {
		return battleHandle{}, 10
	}
	policy, ok := s.duelPolicy()
	if !ok {
		return battleHandle{}, -1
	}
	h, ok := s.reserveBattle(p, 2, now)
	if !ok {
		return battleHandle{}, 1
	}
	b, _ := s.world.Battle(h)
	b.AccountingMode, b.Opponent, b.Resource, b.NextWave = 1, u.presence.Actor.Number(), scene, -1
	if m := s.cfg.data.FindMap(at.Location); m != nil && (m.Extension != nil || !policy.Exempt(int(at.Floor)) && s.battleTrial(p, v) && s.battleTrial(q, u)) {
		b.SkillFlags |= 0x10
	}
	for side, owner := range []*link{p, q} {
		if code := s.enterBattleParty(h, owner, side); code != 0 {
			s.releaseBattle(h)
			return battleHandle{}, code
		}
		b.SideFlags[side] &^= 2
	}
	return h, 0
}

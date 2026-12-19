package app

import (
	"time"

	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/game"
)

func (s *server) npcVictory(h battleHandle, obj game.Handle[game.Object], name string, e npcEncounter, seq int32) {
	b, ok := s.world.Battle(h)
	if !ok {
		return
	}
	now := time.Unix(int64(b.Now), 0)
	if change, hidden := s.world.HideNPC(obj, b.Now, e.minutes, e.mode); hidden {
		s.npcChange(change)
	}
	if e.destination.Floor > 0 {
		for i := 0; i < 5; i++ {
			p, v := s.battlePlayer(h, &b.Roster[0][i])
			if v == nil {
				continue
			}
			if e.mine {
				clears := &v.login.State.DungeonClears
				*clears = [3]int32{seq, clears[0], clears[1]}
			}
			if e.notice > 0 {
				s.sendSelection(p, []byte(Numbers("wiB", e.notice)))
			}
			s.transferFromBattle(p, point(e.destination), now, false, nil, h)
		}
	}
	if !e.mine || e.markFloor <= 0 {
		return
	}
	d := s.cfg.data
	if d.Dungeons != nil && !d.Dungeons.FinishMine(seq) {
		return
	}
	if change, removed := s.world.RemoveMineWarp(e.destination); removed {
		s.npcChange(change)
	}
	if d.Dungeons == nil {
		return
	}
	item := character.NewItem(19111, b.Now, d, s.cfg.primary, s.itemRoll)
	if item == nil {
		return
	}
	item.Text[2] = name
	if marker, ok := s.world.PlaceBox(game.Cell{Map: 1, Floor: e.markFloor, X: 1, Y: 1}, item, b.Now); ok {
		s.fieldPetNotice(marker, false)
	}
}

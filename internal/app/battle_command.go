package app

import (
	"fmt"
	"strings"

	"github.com/dsc1025/cg-server/internal/game"
	"github.com/dsc1025/cg-server/internal/protocol"
	"github.com/dsc1025/cg-server/internal/session"
)

func (s *server) detachCombatant(id session.ID, v *player) bool {
	return s.leaveCombat(id, v, false)
}

func (s *server) leaveCombat(id session.ID, v *player, logout bool) bool {
	h := v.battle
	b, ok := s.world.Battle(h)
	if !ok || v.presence == nil || b.Executing() {
		return false
	}
	e := b.Entry(v.presence.Actor.Number())
	if e == nil || e.Actor.Session != id || e.Actor.Player != &v.login {
		return false
	}
	if !s.exitCombatant(h, b, e, v, logout, false) {
		if !logout || !s.exitCombatant(h, b, e, v, true, true) {
			return false
		}
	}
	for side := range b.Roster {
		for i := 0; i < 5; i++ {
			if b.Roster[side][i].Actor.Player != nil {
				return true
			}
		}
	}
	if !s.releaseBattle(h) {
		b.AbortPending = true
		return false
	}
	return true
}

func (s *server) battleReady(h battleHandle) {
	b, ok := s.world.Battle(h)
	if !ok {
		return
	}
	packet := []byte(textPacket("LYIm", fmt.Sprintf("A|%X|%X|", b.ReadyMask(), uint32(b.Round))))
	for ok {
		for side := range b.Roster {
			for i := 0; i < 5; i++ {
				e := &b.Roster[side][i]
				if e.Actor.State == 5 && b.Type != 3 {
					continue
				}
				if p, _ := s.battlePlayer(h, e); p != nil {
					s.sendSelection(p, packet)
				}
			}
		}
		prev := h
		h = b.Watcher
		b, ok = s.world.Battle(h)
		if ok && (b.Type != 3 || b.PreviousWatcher != prev) {
			return
		}
	}
}

func (s *server) receiveBattleCommand(q request) (outcome, []byte) {
	p := s.links[q.entry.ID.Slot]
	v := s.observer(p)
	if v == nil || p.entry != q.entry {
		return handled, nil
	}
	if protocol.Field(q.fields, 0) == "eL" {
		return s.returnBattle(p, v, int32(q.now.Unix()))
	}
	h := v.battle
	b, ok := s.world.Battle(h)
	if !ok || b.AbortPending || !v.walk.battle || p.recipient.Battle != int32(b.Number) {
		return handled, nil
	}
	n := v.presence.Actor.Number()
	if owner, _ := s.battlePlayer(h, b.Entry(n)); owner != p || b.Entry(n).Exiting {
		return handled, nil
	}
	op := protocol.Field(q.fields, 0)
	text := protocol.Unescape(protocol.Field(q.fields, 1))
	if op == "NgMy" || op == "Rg" && strings.HasPrefix(text, "U") {
		b.Now = int32(q.now.Unix())
		if !s.detachCombatant(q.entry.ID, v) {
			return failed, nil
		}
		reply := s.leaveParty(p, v) + textPacket("Zd", s.cfg.messages[680])
		s.sendSelection(p, []byte(reply))
		if op == "Rg" {
			s.battleReady(h)
		}
		return handled, nil
	}
	if op != "Rg" {
		return handled, nil
	}
	if b.Type == 3 {
		a := &b.Entry(n).Actor
		if strings.HasPrefix(text, "N") && a.CommandCount == 1 {
			a.State = 3
		}
		return handled, nil
	}
	result := b.Submit(n, game.BattleInput{Command: text, Page: v.inventoryPage, Maximum: v.limits.Bag}, s.cfg.data)
	if b.Round == 0 && v.login.State.Debugger != 0 {
		s.cfg.events.print("[战斗] 首轮回令 battle=%d actor=%d op=%q state=%d ready=%X violation=%t", b.Number, n, text[:min(1, len(text))], b.Entry(n).Actor.State, b.ReadyMask(), result.Violation)
	}
	if result.Violation && s.cfg.setup.Numbers["anitcheatingflg"] != 0 {
		p.entry.Closing = true
	}
	if result.WorkFailure != nil {
		work := workRequest{def: result.WorkFailure}
		s.sendSelection(p, []byte(work.result(false, "0|0|0|0|0|0|100")))
	}
	if result.Notify {
		s.battleReady(h)
	}
	return handled, nil
}

package game

import "github.com/dsc1025/cg-server/internal/config"

type fameBounds struct{ low, high int32 }

func readFameBounds(cfg config.Primary) fameBounds {
	low, high := cfg.Integer("minfame", -2000), cfg.Integer("maxfame", 200999)
	if low < -9999999 {
		low = -2000
	}
	if high < 0 {
		high = 200999
	}
	return fameBounds{low, high}
}

func (t battleTargets) changeFame(a *BattleActor, delta int32) {
	if t.Type == 2 || a == nil || a.Player == nil {
		return
	}
	s := &a.Player.State
	if s.MainJob == 1 {
		return
	}
	t.applyFame(a, delta)
}

func (t battleTargets) applyFame(a *BattleActor, delta int32) {
	s := &a.Player.State
	limit := int32(160999)
	switch job := s.JobAncestry; {
	case job >= 200 && job < 370:
		limit = 47999
	case job >= 370 && job < 450:
		limit = 57999
	case job >= 450 && job < 480:
		limit = 43999
	}
	if s.FameGetValue > 0 {
		if s.Fame > limit {
			s.Fame = limit
		} else {
			s.Fame += delta
			if delta > 0 {
				s.FameGetValue = max(0, s.FameGetValue-delta)
			}
		}
	}
	s.Fame = max(t.fame.low, min(t.fame.high, s.Fame))
}

func (t battleTargets) jobCategory(a *BattleActor) int32 {
	if a == nil || a.Player == nil || t.data.Skills == nil {
		return 0
	}
	defs := t.data.Skills
	if i, found := defs.JobIndex[a.Player.State.MainJob]; found && uint(i) < uint(len(defs.Jobs)) {
		return defs.Jobs[i].Fields[1]
	}
	return 0
}

func (t battleTargets) skillFame(a *BattleActor, job, amount int32) {
	if a != nil && a.Player != nil && a.Player.State.DataFlags1&1 == 0 && a.Player.State.JobAncestry == job {
		t.changeFame(a, amount)
	}
}

func (t battleTargets) targetFame(a *BattleActor, target int, job, amount int32, self bool) {
	_, d := t.actorAt(target)
	if d == nil || !self && a == d {
		return
	}
	if _, flags := d.view(t.data.Enemies); flags&1 == 0 {
		t.skillFame(a, job, amount)
	}
}

func (t battleTargets) checkTargetFame(a *BattleActor, target int, heal bool) {
	if a.Player == nil || a.Player.State.DataFlags1&1 != 0 {
		return
	}
	_, d := t.actorAt(target)
	if d == nil || a == d {
		return
	}
	v, flags := d.view(t.data.Enemies)
	if flags&1 == 0 && (heal && v.Kind == 2 || !heal && (v.Kind == 1 || v.Kind == 3)) {
		t.changeFame(a, 0)
	}
}

func (t battleTargets) killFame(a, d *BattleActor, combined bool) {
	if a.Player == nil || a == d || a.Player.State.DataFlags1&1 != 0 {
		return
	}
	v, flags := d.view(t.data.Enemies)
	level := a.Player.State.Level
	if flags&1 != 0 || combined && level > v.Level {
		return
	}
	eligible := int64(level) <= 2*int64(v.Level)+6
	category := t.jobCategory(a)
	if category == 1 && v.Kind == 2 && eligible {
		t.changeFame(a, 10)
	} else if category != 2 {
		return
	}
	if d.creditTag == 1 {
		var gain int32
		if eligible {
			gain = 50
		}
		t.changeFame(a, gain)
	}
}

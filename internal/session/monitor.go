package session

type Policy struct {
	Interval, Count, Wait uint32
	KickFast, KickMacro   bool
}
type Monitor struct {
	deadline, start, count uint32
	Duration               int32
	Seconds, Micros        uint32
}

func (e *Entry) ClockReport(p Policy, now uint32) {
	if p.Interval == 0 || p.Count == 0 || e.phase != Online {
		return
	}
	m := &e.Clock
	if m.deadline == 0 {
		m.start = now
		m.count = 0
		return
	}
	if e.Flags&1 != 0 || m.start == now {
		return
	}
	if m.deadline-5 < now {
		m.count = 0
	} else {
		m.count++
		if m.count == 1 {
			m.start = now
		}
		if m.count >= p.Count {
			if p.KickFast {
				e.Closing = true
				return
			}
			m.count = 0
		}
	}
	m.deadline = now + p.Interval
}
func (e *Entry) Poll(p Policy, now uint32) {
	if p.Interval == 0 || p.Count == 0 || p.Wait == 0 || e.phase != Online || e.Suppressed || e.Flags&1 != 0 {
		return
	}
	if e.Clock.deadline == 0 {
		e.Clock.deadline = now + p.Interval
	} else if e.Clock.deadline+p.Wait < now && p.KickFast {
		e.Closing = true
	}
}
func (e *Entry) Report(p Policy, value int32) bool {
	if value != 1 || e.phase != Online {
		return false
	}
	if e.Flags&1 == 0 {
		if p.KickMacro {
			e.Closing = true
		}
		return false
	}
	return !e.Suppressed
}

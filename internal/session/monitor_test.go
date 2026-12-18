package session

import "testing"

func TestClock(t *testing.T) {
	p := Policy{60, 2, 30, true, true}
	e := Entry{}
	e.phase = Online
	e.Poll(p, 100)
	e.ClockReport(p, 156)
	e.ClockReport(p, 157)
	e.ClockReport(p, 157)
	if e.Closing || e.Clock.count != 1 {
		t.Fatal("jitter or duplicate")
	}
	e.ClockReport(p, 158)
	if !e.Closing {
		t.Fatal("fast")
	}
	e.Closing = false
	e.Poll(p, 247)
	if e.Closing {
		t.Fatal("boundary")
	}
	e.Poll(p, 248)
	if !e.Closing {
		t.Fatal("late")
	}
	e.Closing = false
	e.Flags = 1
	if !e.Report(p, 1) || e.Closing {
		t.Fatal("exemption")
	}
	e.Flags = 0
	e.Report(p, 1)
	if !e.Closing {
		t.Fatal("macro")
	}
}

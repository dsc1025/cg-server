package app

import (
	"github.com/dsc1025/cg-server/internal/resource"
	"io"
	"testing"
	"time"
)

func TestTimedArea(t *testing.T) {
	s, clients := visibilityServer(t)
	d := s.cfg.data
	v := s.observer(s.links[0])
	loc := resource.Location{Floor: 1}
	d.Areas = []resource.Area{{Fields: [33]int32{1: 8, 5: 1, 6: 39, 7: 30, 8: 40, 9: 30, 10: 2}}}
	d.Effects = []resource.Effect{{Location: loc, Mask: 7, Enabled: true, Schedule: [5]string{"*", "*", "22", "0", "20"}}, {Location: loc, Mask: 2, Schedule: [5]string{"*", "*", "22", "0", "20"}}}
	p := resource.Point{Location: loc, X: 40, Y: 30}
	if !v.updateArea(d, p) || v.techArea(d, 8).best != 0 {
		t.Fatal("area")
	}
	p.X++
	if !v.updateArea(d, p) || v.techArea(d, 8).best != -1 {
		t.Fatal("leaving")
	}
	at := time.Date(2026, 12, 18, 22, 0, 0, 0, time.UTC)
	read := func(want string) {
		buf := make([]byte, len(want))
		if _, err := io.ReadFull(clients[0], buf); err != nil || string(buf) != want {
			t.Fatal(string(buf), err)
		}
	}
	s.refreshEffects(at)
	if v.effectMask != 0 {
		t.Fatal("exclusive start")
	}
	s.refreshEffects(at.Add(time.Second))
	want := "zzd 0 0  \nzzd 7 1  \nzzd 2 0  \n"
	read(want)
	if v.effectMask != 5 {
		t.Fatal("mask order")
	}
	s.refreshEffects(at.Add(10 * time.Second))
	s.refreshEffects(at.Add(20 * time.Second))
	read("zzd 0 0  \n")
	if v.effectMask != 0 {
		t.Fatal("expiry")
	}
	v.effectPackets(d, loc, at.Add(time.Second))
	p.Floor = 2
	if !v.updateArea(d, p) || v.effectPackets(d, p.Location, at.Add(time.Second)) != "zzd 0 0  \n" || v.effectMask != 0 {
		t.Fatal("map transfer")
	}
}

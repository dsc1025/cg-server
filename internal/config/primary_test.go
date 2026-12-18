package config

import (
	"strings"
	"testing"
)

func TestPrimary(t *testing.T) {
	p := parsePrimary([]byte(" A = 'x;#y' # tail\rA=wrong\nb=-0x10zzz\nc=077\nd=2147483649\ne=\"9\"\nempty=\nempty=a\n" + strings.Repeat("z", 1024) + "=1\n[other]\nignored=1"))
	if len(p) != 6 || p.Text("a", "", 32) != "x;#y" || p.Integer("B", 0) != -16 || p.Integer("c", 0) != 63 || p.Integer("d", 0) != 2147483647 || p.Integer("e", 1) != 0 || p.Text("empty", "fallback", 32) != "fallback" || p.Paths()["loginpointfile"] != "data/loginPoints.yml" {
		t.Fatal(p)
	}
	if v, e := LoadPrimary("absent.cf"); e != nil || v != nil || v.Integer("a", 5) != 5 {
		t.Fatal(v, e)
	}
}

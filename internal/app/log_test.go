package app

import (
	"bytes"
	"errors"
	"log"
	"strings"
	"testing"
)

func TestSaveRetryLogging(t *testing.T) {
	var out bytes.Buffer
	p := &pendingJob{job: orderedJob{kind: jobSAVE}}
	q := ordered{events: eventLog{log.New(&out, "", 0)}, pending: []*pendingJob{p}}
	err := errors.New("secret-in-error")
	q.complete(p, err)
	q.complete(p, err)
	q.complete(p, nil)
	got := out.String()
	if strings.Count(got, "等待重试") != 1 || strings.Count(got, "任务已恢复") != 1 || strings.Contains(got, err.Error()) {
		t.Fatalf("unexpected retry log: %q", got)
	}
}

func TestBusinessLogRedaction(t *testing.T) {
	var out bytes.Buffer
	events := eventLog{log.New(&out, "", 0)}
	const secret = "sensitive-value"
	events.registration(7, secret)
	events.print("[登录] %s", businessError(errors.New(secret)))
	got := out.String()
	if strings.Contains(got, secret) || !strings.Contains(got, "未知结果") || !strings.Contains(got, "处理异常") {
		t.Fatalf("unexpected business log: %q", got)
	}
}

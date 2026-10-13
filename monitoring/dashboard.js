"use strict";

(() =>
{
    const $ = id => document.getElementById(id);
    const escape = value => String(value ?? "").replace(/[&<>"']/g, c => ({"&":"&amp;", "<":"&lt;", ">":"&gt;", '"':"&quot;", "'":"&#39;"})[c]);
    const number = value => Number.isFinite(value) ? value.toLocaleString("ko-KR", {maximumFractionDigits: 1}) : "—";
    const weights = {survival:"생존", wealth:"재산", aggression:"공격성", plunder:"약탈", trade:"거래", hunt:"사냥", exploration:"탐험", enlightenment:"깨달음", faith:"신앙", loyalty:"충성", fear:"공포", greed:"탐욕", mercy:"자비", social:"교류", crime:"범죄"};
    const actions = {idle:"대기", hunt:"사냥", trade:"거래", attack:"전투", plunder:"유품 회수", escape:"도주", rest:"휴식", meditate:"수행", patrol:"순찰", explore:"채집", heal:"치료"};
    let state = null;
    let stream = null;
    let selected = "";
    let receivedAt = 0;
    let imported = false;
    let villageSignature = "";

    function badge(text, kind)
    {
        $("status").textContent = text;
        $("status").className = `badge ${kind}`;
    }

    function notice(text, error = false)
    {
        $("notice").textContent = text;
        $("notice").className = error ? "notice error" : "notice";
    }

    function progress(value, max = 100)
    {
        const percent = Math.max(0, Math.min(100, Number.isFinite(value / max) ? value / max * 100 : 0));
        return `<div class="bar ${percent < 30 ? "low" : ""}"><i style="width:${percent}%"></i></div>`;
    }

    function validate(data)
    {
        if (!data || data.schema_version !== 1 || data.type !== "world_state" || data.scope !== "overworld" ||
            typeof data.session_id !== "string" || !Number.isFinite(data.sequence) || !Number.isFinite(data.generated_unix_ms) ||
            !data.totals || !Array.isArray(data.villages) || !Array.isArray(data.npcs) || !Array.isArray(data.mobs) || !Array.isArray(data.events))
        {
            throw new Error("지원하는 world_state JSON 형식이 아닙니다.");
        }
        if (!Number.isSafeInteger(data.sequence) || data.sequence < 0 || Number.isNaN(new Date(data.generated_unix_ms).getTime()))
            throw new Error("상태 순번 또는 생성 시각이 올바르지 않습니다.");
        const totals = ["villages", "npcs", "npcs_alive", "mobs", "mobs_alive", "mobs_respawning", "trades", "npc_deaths"];
        if (!totals.every(key => Number.isFinite(data.totals[key]))) throw new Error("전체 개수 데이터가 올바르지 않습니다.");
        const numeric = (object, keys) => object && keys.every(key => Number.isFinite(object[key]));
        const position = p => numeric(p, ["x", "y"]);
        const inventory = i => numeric(i, ["meat", "hide", "herb", "weapon"]);
        if (!data.villages.every(v => typeof v.id === "string" && typeof v.name === "string" && position(v.position) &&
                numeric(v, ["radius", "residents", "alive", "present_npcs", "guards_present", "wanted_present", "security_index", "assets", "avg_hp_pct", "avg_enlightenment", "mobs", "mobs_alive", "trades"]) && v.radius > 0 && inventory(v.prices)) ||
            !data.npcs.every(n => typeof n.id === "string" && typeof n.name === "string" && typeof n.village_id === "string" &&
                typeof n.village_name === "string" && typeof n.job === "string" && typeof n.action === "string" && typeof n.alive === "boolean" &&
                numeric(n, ["hp", "max_hp", "stamina", "money", "assets", "equipment", "skill", "enlightenment", "faith", "relationship", "crime", "wanted", "guard_risk", "respawn_protection_s"]) && n.max_hp > 0 &&
                position(n.position) && position(n.home) && inventory(n.inventory) && numeric(n.weights, Object.keys(weights)) && numeric(n.scores, Object.keys(actions)) && n.target && typeof n.target.name === "string") ||
            !data.mobs.every(m => typeof m.id === "string" && typeof m.name === "string" && typeof m.alive === "boolean" && position(m.position) && numeric(m, ["hp", "max_hp", "respawn_s"])))
        {
            throw new Error("개체 또는 마을 데이터가 올바르지 않습니다.");
        }
        if (data.totals.villages !== data.villages.length || data.totals.npcs !== data.npcs.length || data.totals.mobs !== data.mobs.length ||
            new Set(data.npcs.map(n => n.id)).size !== data.npcs.length)
            throw new Error("전체 개수 또는 NPC 식별자가 맞지 않습니다.");
        return data;
    }

    function receive(data, fromFile = false)
    {
        validate(data);
        if (!fromFile && state && !imported && data.session_id === state.session_id && data.sequence <= state.sequence) return;
        if (!state || data.session_id !== state.session_id) selected = "";
        state = data;
        imported = fromFile;
        receivedAt = performance.now();
        badge(fromFile ? "저장된 스냅샷" : "실시간 수신", fromFile ? "waiting" : "live");
        $("updated").textContent = `상태 시각 ${new Date(data.generated_unix_ms).toLocaleTimeString("ko-KR")}`;
        $("worldTime").textContent = `월드 ${number(data.world_time_s)}초 · 메시지 #${data.sequence}`;
        $("download").disabled = false;
        notice(fromFile ? "불러온 JSON을 표시하고 있습니다. 실시간 상태를 보려면 연결 버튼을 누르세요." :
            "약 1초마다 상태를 수신합니다. 마을 카드를 선택하면 해당 주민을 모아 볼 수 있습니다.");
        render();
    }

    function connect()
    {
        if (stream) stream.close();
        stream = null;
        imported = false;
        let url;
        try
        {
            url = new URL($("endpoint").value);
            if (url.protocol !== "http:" || !["127.0.0.1", "localhost"].includes(url.hostname) || url.username || url.password)
                throw new Error("http://127.0.0.1:포트 또는 http://localhost:포트 주소를 입력하세요.");
        }
        catch (error)
        {
            badge("주소 확인", "error");
            notice(error.message, true);
            return;
        }
        $("endpoint").value = url.origin;
        try { localStorage.setItem("gse-monitor-endpoint", url.origin); } catch (_) { /* Local storage is optional. */ }
        badge("연결 중", "waiting");
        notice("게임이 실행 중인지 확인하세요. 서버가 준비되면 자동으로 연결됩니다.");
        const source = new EventSource(`${url.origin}/api/events`);
        stream = source;
        source.addEventListener("state", event =>
        {
            if (stream !== source) return;
            try { receive(JSON.parse(event.data)); }
            catch (error) { badge("JSON 오류", "error"); notice(error.message, true); }
        });
        source.onopen = () =>
        {
            if (stream === source) badge("상태 수신 대기", "waiting");
        };
        source.onerror = () =>
        {
            if (stream !== source) return;
            badge("연결 끊김 · 재시도", "offline");
            notice("게임 종료·포트 변경·서버 연결을 확인하세요. 마지막 상태를 보존하며 자동 재연결합니다.");
        };
    }

    function render()
    {
        const t = state.totals;
        const cards = [
            ["마을", t.villages, "각 마을의 현재 상태"],
            ["NPC", t.npcs_alive, `등록 ${number(t.npcs)}명 · 즉시 부활`],
            ["생존 몹", t.mobs_alive, `전체 ${number(t.mobs)}개체`],
            ["리젠 대기", t.mobs_respawning, "멧돼지 5초 · 원혼 7초"],
            ["누적 거래", t.trades, "이번 실행의 물품 이전"],
            ["NPC 사망", t.npc_deaths, "누적 사망 · 인구 유지"]
        ];
        $("totals").innerHTML = cards.map(([label, value, hint]) => `<div class="stat"><div class="label">${label}</div><strong>${number(value)}</strong><div class="hint">${escape(hint)}</div></div>`).join("");
        const signature = JSON.stringify(state.villages.map(v => [v.id, v.name]));
        if (signature !== villageSignature)
        {
            const old = $("villageFilter").value;
            $("villageFilter").innerHTML = '<option value="">모든 마을</option>' + state.villages.map(v => `<option value="${escape(v.id)}">${escape(v.name)}</option>`).join("");
            $("villageFilter").value = state.villages.some(v => v.id === old) ? old : "";
            villageSignature = signature;
        }
        $("villages").innerHTML = state.villages.map(v => `
            <button class="village ${$("villageFilter").value === v.id ? "selected" : ""}" data-village="${escape(v.id)}" aria-label="${escape(v.name)} 주민 보기">
                <div class="village-head"><span class="village-name">${escape(v.name)}</span><span class="security ${v.security_index < 70 ? "danger" : ""}">치안 ${number(v.security_index)}</span></div>
                ${progress(v.avg_hp_pct)}
                <div class="village-grid"><span>소속 주민<b>${number(v.residents)}명</b></span><span>현재 체류<b>${number(v.present_npcs)}명</b></span><span>총자산<b>${number(v.assets)}전</b></span><span>평균 체력<b>${number(v.avg_hp_pct)}%</b></span><span>경비 / 수배<b>${number(v.guards_present)} / ${number(v.wanted_present)}</b></span><span>누적 거래<b>${number(v.trades)}회</b></span><span>평균 깨달음<b>${number(v.avg_enlightenment)}</b></span><span>권역 몹<b>${number(v.mobs_alive)} / ${number(v.mobs)}</b></span></div>
                <div class="prices">기준 시세 · 고기 ${number(v.prices.meat)} / 가죽 ${number(v.prices.hide)} / 약초 ${number(v.prices.herb)} / 무기 ${number(v.prices.weapon)}</div>
            </button>`).join("");
        renderNpcs();
        renderMap();
        $("mobCount").textContent = `생존 ${t.mobs_alive} / 전체 ${t.mobs}`;
        $("mobRows").innerHTML = state.mobs.map(m => `<tr><td>${escape(m.name)} <span class="muted">#${escape(m.id)}</span></td><td>${escape(state.villages.find(v => v.id === m.village_id)?.name ?? "—")}</td><td class="${m.alive ? "" : "danger-text"}">${m.alive ? "생존" : `리젠 ${number(m.respawn_s)}초`}</td><td>${number(m.hp)} / ${number(m.max_hp)}</td></tr>`).join("");
        $("events").innerHTML = state.events.length ? state.events.map(text => `<li>${escape(text)}</li>`).join("") : '<li class="muted">최근 사건 없음</li>';
        if ($("raw").parentElement.open) $("raw").textContent = JSON.stringify(state, null, 2);
    }

    function renderNpcs()
    {
        if (!state) return;
        const search = $("search").value.trim().toLocaleLowerCase();
        const village = $("villageFilter").value;
        const job = $("jobFilter").value;
        const list = state.npcs.filter(n => (!village || n.village_id === village) && (!job || n.job_key === job) &&
            `${n.name} ${n.job} ${n.action}`.toLocaleLowerCase().includes(search));
        list.sort((a, b) =>
        {
            switch ($("sort").value)
            {
                case "hp": return a.hp / a.max_hp - b.hp / b.max_hp || a.name.localeCompare(b.name, "ko");
                case "assets": return b.assets - a.assets || a.name.localeCompare(b.name, "ko");
                case "wanted": return b.wanted - a.wanted || a.name.localeCompare(b.name, "ko");
                default: return a.name.localeCompare(b.name, "ko");
            }
        });
        if (!selected || !state.npcs.some(n => n.id === selected)) selected = list[0]?.id ?? "";
        $("npcCount").textContent = `${list.length} / ${state.npcs.length}명`;
        $("npcRows").innerHTML = list.length ? list.map(n => `<tr class="${n.id === selected ? "selected" : ""}"><td><button class="name-button" data-npc="${escape(n.id)}">${escape(n.name)}<small>${escape(n.village_name)}</small></button></td><td>${escape(n.job)}</td><td>${escape(n.action)}${n.respawn_protection_s > 0 ? ' <span class="muted">보호</span>' : ""}</td><td>${number(n.hp)} / ${number(n.max_hp)}${progress(n.hp, n.max_hp)}</td><td>${number(n.assets)}전</td><td class="${n.wanted >= 20 ? "danger-text" : ""}">${number(n.wanted)}</td><td>${number(n.enlightenment)}</td></tr>`).join("") : '<tr><td colspan="7" class="empty">조건에 맞는 NPC가 없습니다.</td></tr>';
        renderDetail();
    }

    function renderDetail()
    {
        const n = state?.npcs.find(n => n.id === selected);
        if (!n) { $("detail").textContent = "NPC 목록에서 이름을 선택하세요."; return; }
        const values = [["소속 마을", n.village_name], ["직업", n.job], ["현재 행동", n.action], ["목표", n.target.name || "거점 / 자유 행동"], ["소지금", `${number(n.money)}전`], ["총자산", `${number(n.assets)}전`], ["기력", number(n.stamina)], ["깨달음 / 신앙", `${number(n.enlightenment)} / ${number(n.faith)}`], ["장비 / 숙련", `+${n.equipment} / ${number(n.skill)}`], ["플레이어 관계", number(n.relationship)], ["범죄 / 수배", `${number(n.crime)} / ${number(n.wanted)}`], ["경비 위험", number(n.guard_risk)]];
        $("detail").innerHTML = `<div class="detail-title">${escape(n.name)}</div><div class="muted">ID ${escape(n.id)} · ${n.alive ? "생존" : "사망"} ${n.respawn_protection_s > 0 ? `/ 부활 보호 ${number(n.respawn_protection_s)}초` : ""}</div><div class="detail-grid">${values.map(([label, value]) => `<div><div class="label">${label}</div><b>${escape(value)}</b></div>`).join("")}</div><div class="muted">위치 (${number(n.position.x)}, ${number(n.position.y)}) · 거점 (${number(n.home.x)}, ${number(n.home.y)})</div><div class="subheading">인벤토리</div><div>고기 ${number(n.inventory.meat)} · 가죽 ${number(n.inventory.hide)} · 약초 ${number(n.inventory.herb)} · 무기 ${number(n.inventory.weapon)}</div><div class="subheading">행동 가중치</div>${Object.entries(weights).map(([key, label]) => `<div class="weight"><span>${label}</span>${progress(n.weights[key])}<span>${number(n.weights[key])}</span></div>`).join("")}<div class="subheading">판단 점수 · 높은 순</div>${Object.entries(n.scores).sort((a, b) => b[1] - a[1]).slice(0, 5).map(([key, score]) => `<div>${escape(actions[key] ?? key)} <span class="muted">${number(score)}</span></div>`).join("")}`;
    }

    function renderMap()
    {
        const point = p => p && Number.isFinite(p.x) && Number.isFinite(p.y) && Math.abs(p.x) <= 24 && Math.abs(p.y) <= 24;
        let content = '<path d="M-22 0H22M0-22V22" stroke="#263943" stroke-width=".12"/><rect x="-22" y="-22" width="44" height="44" fill="none" stroke="#30444d" stroke-width=".12"/>';
        for (const v of state.villages)
        {
            if (!point(v.position)) continue;
            content += `<rect x="${v.position.x - v.radius}" y="${v.position.y - v.radius}" width="${v.radius * 2}" height="${v.radius * 2}" rx=".5" fill="#22423e" opacity=".6"/><text x="${v.position.x}" y="${v.position.y - v.radius - .7}">${escape(v.name)}</text>`;
        }
        for (const m of state.mobs)
        {
            if (point(m.position)) content += `<circle cx="${m.position.x}" cy="${m.position.y}" r=".32" fill="${m.alive ? "#e9bd77" : "none"}" stroke="#e9bd77" stroke-width=".12"><title>${escape(m.name)} #${escape(m.id)} ${m.alive ? "생존" : "리젠 대기"}</title></circle>`;
        }
        for (const n of state.npcs)
        {
            if (point(n.position)) content += `<circle class="npc" data-npc="${escape(n.id)}" cx="${n.position.x}" cy="${n.position.y}" r="${n.id === selected ? .6 : .35}" fill="${n.job_key === "raider" ? "#e58c76" : "#73d9c2"}" stroke="${n.id === selected ? "#fff" : "none"}" stroke-width=".15"><title>${escape(n.name)} · ${escape(n.action)}</title></circle>`;
        }
        if (state.player?.present && point(state.player.position)) content += `<circle cx="${state.player.position.x}" cy="${state.player.position.y}" r=".45" fill="#fff"><title>플레이어</title></circle>`;
        $("map").innerHTML = content;
    }

    $("connect").addEventListener("click", connect);
    for (const id of ["search", "villageFilter", "jobFilter", "sort"])
        $(id).addEventListener(id === "search" ? "input" : "change", () => { selected = ""; if (state) render(); });
    $("villages").addEventListener("click", event =>
    {
        const card = event.target.closest("[data-village]");
        if (!card) return;
        $("villageFilter").value = $("villageFilter").value === card.dataset.village ? "" : card.dataset.village;
        selected = "";
        render();
    });
    for (const id of ["npcRows", "map"])
        $(id).addEventListener("click", event =>
        {
            const item = event.target.closest("[data-npc]");
            if (!item) return;
            selected = item.dataset.npc;
            renderNpcs();
            renderMap();
        });
    $("raw").parentElement.addEventListener("toggle", () =>
    {
        if (state && $("raw").parentElement.open) $("raw").textContent = JSON.stringify(state, null, 2);
    });
    $("download").addEventListener("click", () =>
    {
        if (!state) return;
        const url = URL.createObjectURL(new Blob([JSON.stringify(state, null, 2)], {type: "application/json;charset=utf-8"}));
        const link = document.createElement("a");
        link.href = url;
        link.download = `world_${new Date(state.generated_unix_ms).toISOString().replace(/[:.]/g, "-")}.json`;
        link.click();
        setTimeout(() => URL.revokeObjectURL(url), 1000);
    });
    $("importButton").addEventListener("click", () => $("import").click());
    $("import").addEventListener("change", async () =>
    {
        const file = $("import").files[0];
        if (!file) return;
        try
        {
            if (file.size > 10 * 1024 * 1024) throw new Error("10MB 이하 JSON 파일을 선택하세요.");
            const data = validate(JSON.parse(await file.text()));
            if (stream) stream.close();
            stream = null;
            receive(data, true);
        }
        catch (error) { notice(`불러오기 실패: ${error.message}`, true); }
        $("import").value = "";
    });
    setInterval(() =>
    {
        if (imported || !state || !stream) return;
        if (performance.now() - receivedAt > 3500 && stream.readyState === EventSource.OPEN)
        {
            badge("갱신 지연", "waiting");
            notice("연결은 유지 중이지만 최근 상태가 도착하지 않았습니다. 게임 일시정지나 갱신 상태를 확인하세요.");
        }
    }, 1000);
    let saved = "";
    try { saved = localStorage.getItem("gse-monitor-endpoint") ?? ""; } catch (_) { /* Optional. */ }
    $("endpoint").value = location.protocol === "http:" && ["127.0.0.1", "localhost"].includes(location.hostname) ? location.origin : saved || "http://127.0.0.1:8765";
    connect();
})();

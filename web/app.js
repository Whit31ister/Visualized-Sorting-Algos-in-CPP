(() => {
    "use strict";

    // ==================== CONSTANTS & STATE ====================
    const CHECKPOINT_INTERVAL = 128;

    const state = {
        algorithms: [],
        algoMap: new Map(),
        selectedAlgo: "quick",
        size: 48,
        minVal: 5,
        maxVal: 180,
        preset: "random",
        baseArray: [],
        soundEnabled: false,
        activeView: "visualize",

        // Main visualization trace player
        player: null,
        speedStepsPerSec: 60,
        requestSeq: 0,

        // Compare / Race state
        raceA: null,
        raceB: null,
        racePlaying: false,
        raceSpeedStepsPerSec: 90,
        raceRafId: null,
        raceLastTs: 0,
        raceAccA: 0,
        raceAccB: 0,

        // Benchmark results
        benchResults: [],
        benchMetric: "nativeTimeUs",
    };

    // ==================== DOM REFERENCES ====================
    const $ = (id) => document.getElementById(id);

    const els = {
        backendStatus: $("backendStatus"),
        errorBanner: $("errorBanner"),
        soundToggle: $("soundToggle"),
        themeToggle: $("themeToggle"),
        shortcutsBtn: $("shortcutsBtn"),
        shortcutsModal: $("shortcutsModal"),
        closeShortcutsBtn: $("closeShortcutsBtn"),

        // Visualize view
        algoList: $("algoList"),
        sizeSlider: $("sizeSlider"),
        sizeReadout: $("sizeReadout"),
        presetGrid: $("presetGrid"),
        minValInput: $("minValInput"),
        maxValInput: $("maxValInput"),
        shuffleBtn: $("shuffleBtn"),
        customArrayInput: $("customArrayInput"),
        applyCustomBtn: $("applyCustomBtn"),

        algoTitle: $("algoTitle"),
        algoCategory: $("algoCategory"),
        algoDescription: $("algoDescription"),
        verifiedBadge: $("verifiedBadge"),
        truncatedBadge: $("truncatedBadge"),
        runAgainBtn: $("runAgainBtn"),
        metaBest: $("metaBest"),
        metaAvg: $("metaAvg"),
        metaWorst: $("metaWorst"),
        metaSpace: $("metaSpace"),
        metaStable: $("metaStable"),

        statComparisons: $("statComparisons"),
        statComparisonsTotal: $("statComparisonsTotal"),
        statSwaps: $("statSwaps"),
        statSwapsTotal: $("statSwapsTotal"),
        statWrites: $("statWrites"),
        statWritesTotal: $("statWritesTotal"),
        statNativeTime: $("statNativeTime"),

        opStatusPill: $("opStatusPill"),
        vizCanvas: $("vizCanvas"),
        playPauseBtn: $("playPauseBtn"),
        playPauseIcon: $("playPauseIcon"),
        playPauseLabel: $("playPauseLabel"),
        stepBackBtn: $("stepBackBtn"),
        stepFwdBtn: $("stepFwdBtn"),
        restartBtn: $("restartBtn"),
        skipEndBtn: $("skipEndBtn"),
        stepScrubber: $("stepScrubber"),
        stepReadout: $("stepReadout"),
        speedSlider: $("speedSlider"),
        speedReadout: $("speedReadout"),

        // Compare view
        compareSizeLabel: $("compareSizeLabel"),
        compareShuffleBtn: $("compareShuffleBtn"),
        runBenchmarkBtn: $("runBenchmarkBtn"),
        raceSelectA: $("raceSelectA"),
        raceSelectB: $("raceSelectB"),
        raceStartBtn: $("raceStartBtn"),
        racePlayPauseBtn: $("racePlayPauseBtn"),
        raceRestartBtn: $("raceRestartBtn"),
        raceSpeedSlider: $("raceSpeedSlider"),
        raceSpeedReadout: $("raceSpeedReadout"),
        raceTitleA: $("raceTitleA"),
        raceTitleB: $("raceTitleB"),
        raceStateA: $("raceStateA"),
        raceStateB: $("raceStateB"),
        raceTimeA: $("raceTimeA"),
        raceTimeB: $("raceTimeB"),
        raceCanvasA: $("raceCanvasA"),
        raceCanvasB: $("raceCanvasB"),
        raceCmpA: $("raceCmpA"),
        raceCmpB: $("raceCmpB"),
        raceSwpA: $("raceSwpA"),
        raceSwpB: $("raceSwpB"),
        raceStepA: $("raceStepA"),
        raceStepB: $("raceStepB"),
        raceProgressA: $("raceProgressA"),
        raceProgressB: $("raceProgressB"),
        benchMetricSwitch: $("benchMetricSwitch"),
        benchChart: $("benchChart"),
        benchTableBody: $("benchTableBody"),
        benchmarkSubtitle: $("benchmarkSubtitle"),

        // Test Suite view
        testCustomInput: $("testCustomInput"),
        runTestsBtn: $("runTestsBtn"),
        testSummaryBanner: $("testSummaryBanner"),
        testSummaryBadge: $("testSummaryBadge"),
        testSummaryTitle: $("testSummaryTitle"),
        testSummarySub: $("testSummarySub"),
        testSummaryTime: $("testSummaryTime"),
        testMatrixHead: $("testMatrixHead"),
        testMatrixBody: $("testMatrixBody"),
    };

    // ==================== AUDIO SYNTHESIZER ====================
    let audioCtx = null;
    let lastToneTime = 0;

    function playStepTone(op, value, minVal, maxVal) {
        if (!state.soundEnabled) return;
        const nowPerf = performance.now();
        if (nowPerf - lastToneTime < 28) return; // Rate-limit for clean audio at high speeds
        lastToneTime = nowPerf;

        try {
            if (!audioCtx) {
                const AudioCtx = window.AudioContext || window.webkitAudioContext;
                if (!AudioCtx) return;
                audioCtx = new AudioCtx();
            }
            if (audioCtx.state === "suspended") {
                audioCtx.resume();
            }

            const span = Math.max(1, maxVal - minVal);
            const norm = Math.max(0, Math.min(1, (value - minVal) / span));
            const freq = 220 * Math.pow(2, norm * 2.0); // 220Hz -> 880Hz

            const osc = audioCtx.createOscillator();
            const gain = audioCtx.createGain();
            osc.type = op === 0 ? "sine" : "triangle";
            osc.frequency.setValueAtTime(freq, audioCtx.currentTime);

            const peak = op === 0 ? 0.045 : 0.075;
            const dur = op === 0 ? 0.035 : 0.05;
            const t = audioCtx.currentTime;
            gain.gain.setValueAtTime(0.0001, t);
            gain.gain.exponentialRampToValueAtTime(peak, t + 0.005);
            gain.gain.exponentialRampToValueAtTime(0.0001, t + dur);

            osc.connect(gain);
            gain.connect(audioCtx.destination);
            osc.start(t);
            osc.stop(t + dur + 0.005);
        } catch (_) {
            // Ignore audio errors when restricted by browser policy
        }
    }

    // ==================== HELPERS ====================
    function showError(msg) {
        if (!msg) {
            els.errorBanner.classList.add("hidden");
            els.errorBanner.textContent = "";
            return;
        }
        els.errorBanner.textContent = msg;
        els.errorBanner.classList.remove("hidden");
    }

    function formatTimeUs(us) {
        if (us == null || Number.isNaN(us)) return "—";
        if (us >= 1000) return `${(us / 1000).toFixed(2)} ms`;
        return `${Number(us).toFixed(2)} µs`;
    }

    function formatNumber(n) {
        return Number(n || 0).toLocaleString();
    }

    function sliderToSpeed(sliderVal) {
        // Exponential scale: 0 -> 1 step/s, 100 -> 2500 steps/s
        const t = Number(sliderVal) / 100;
        return Math.max(1, Math.round(Math.pow(2500, t)));
    }

    function formatSpeed(sps) {
        if (sps >= 1000) return `${(sps / 1000).toFixed(1)}k /s`;
        return `${sps} /s`;
    }

    function parseCustomArrayText(raw) {
        const trimmed = raw.trim();
        if (!trimmed) return { ok: false, error: "Enter comma- or space-separated integers." };
        const tokens = trimmed.split(/[\s,]+/).filter(Boolean);
        if (tokens.length > 2000) {
            return { ok: false, error: "Maximum custom array size is 2,000 elements." };
        }
        const arr = [];
        for (const tok of tokens) {
            if (!/^-?\d+$/.test(tok)) {
                return { ok: false, error: `Invalid integer: "${tok}"` };
            }
            const num = Number.parseInt(tok, 10);
            if (num < -100000 || num > 100000) {
                return { ok: false, error: "Values must be between -100,000 and 100,000." };
            }
            arr.push(num);
        }
        return { ok: true, array: arr };
    }

    function generateDataset(size, minVal, maxVal, preset) {
        const lo = Math.min(minVal, maxVal);
        const hi = Math.max(minVal, maxVal);
        const span = Math.max(1, hi - lo);
        const arr = new Array(size);

        if (preset === "reversed") {
            for (let i = 0; i < size; i++) {
                arr[i] = Math.round(hi - (i / Math.max(1, size - 1)) * span);
            }
            return arr;
        }

        if (preset === "nearly") {
            for (let i = 0; i < size; i++) {
                arr[i] = Math.round(lo + (i / Math.max(1, size - 1)) * span);
            }
            const swaps = Math.max(1, Math.floor(size * 0.1));
            for (let s = 0; s < swaps; s++) {
                const a = Math.floor(Math.random() * size);
                const b = Math.max(0, Math.min(size - 1, a + Math.floor(Math.random() * 7) - 3));
                const tmp = arr[a];
                arr[a] = arr[b];
                arr[b] = tmp;
            }
            return arr;
        }

        if (preset === "few") {
            const buckets = 5;
            const palette = [];
            for (let k = 0; k < buckets; k++) {
                palette.push(Math.round(lo + (k / (buckets - 1)) * span));
            }
            for (let i = 0; i < size; i++) {
                arr[i] = palette[Math.floor(Math.random() * buckets)];
            }
            return arr;
        }

        if (preset === "mountain") {
            const mid = Math.floor(size / 2);
            for (let i = 0; i < size; i++) {
                const dist = i <= mid
                    ? i / Math.max(1, mid)
                    : (size - 1 - i) / Math.max(1, size - 1 - mid);
                arr[i] = Math.round(lo + dist * span);
            }
            return arr;
        }

        // Default: evenly spaced or random values shuffled
        for (let i = 0; i < size; i++) {
            arr[i] = Math.round(lo + (i / Math.max(1, size - 1)) * span);
        }
        for (let i = size - 1; i > 0; i--) {
            const j = Math.floor(Math.random() * (i + 1));
            const tmp = arr[i];
            arr[i] = arr[j];
            arr[j] = tmp;
        }
        return arr;
    }

    async function apiFetch(path, options = {}) {
        const res = await fetch(path, {
            headers: { "Content-Type": "application/json" },
            ...options,
        });
        const data = await res.json().catch(() => ({}));
        if (!res.ok) {
            throw new Error(data.error || `HTTP ${res.status}`);
        }
        return data;
    }

    // ==================== TRACE PLAYER ====================
    class TracePlayer {
        constructor(traceData) {
            this.data = traceData;
            this.initial = traceData.initial || [];
            this.steps = traceData.steps || [];
            this.totalSteps = this.steps.length;
            this.currentStep = 0;
            this.values = this.initial.slice();
            this.activeOp = -1;
            this.activeA = -1;
            this.activeB = -1;
            this.comparisons = 0;
            this.swaps = 0;
            this.writes = 0;
            this.playing = false;
            this.rafId = null;
            this.lastTs = 0;
            this.accumulator = 0;

            // Compute value bounds for consistent canvas scaling
            let minV = 0;
            let maxV = 1;
            if (this.initial.length > 0) {
                minV = this.initial[0];
                maxV = this.initial[0];
                for (const v of this.initial) {
                    if (v < minV) minV = v;
                    if (v > maxV) maxV = v;
                }
            }
            this.minValue = minV;
            this.maxValue = maxV;

            // Precompute checkpoints every CHECKPOINT_INTERVAL steps for instant scrubbing
            this.checkpoints = [];
            const working = this.initial.slice();
            let c = 0;
            let s = 0;
            let w = 0;
            this.checkpoints.push({ values: working.slice(), comparisons: 0, swaps: 0, writes: 0 });
            for (let i = 0; i < this.steps.length; i++) {
                const st = this.steps[i];
                const op = st[0];
                if (op === 0) c++;
                else if (op === 1) s++;
                const patchCount = (st.length - 3) / 2;
                if (patchCount > 0) {
                    w += patchCount;
                    for (let p = 3; p < st.length; p += 2) {
                        working[st[p]] = st[p + 1];
                    }
                }
                if ((i + 1) % CHECKPOINT_INTERVAL === 0) {
                    this.checkpoints.push({
                        values: working.slice(),
                        comparisons: c,
                        swaps: s,
                        writes: w,
                    });
                }
            }
        }

        isFinished() {
            return this.currentStep >= this.totalSteps;
        }

        applyOneStep(index) {
            const st = this.steps[index];
            const op = st[0];
            this.activeOp = op;
            this.activeA = st[1];
            this.activeB = st[2];
            if (op === 0) this.comparisons++;
            else if (op === 1) this.swaps++;
            for (let p = 3; p < st.length; p += 2) {
                this.values[st[p]] = st[p + 1];
                this.writes++;
            }
        }

        stepForward(emitSound = false) {
            if (this.currentStep >= this.totalSteps) {
                this.activeOp = -1;
                this.activeA = -1;
                this.activeB = -1;
                return false;
            }
            this.applyOneStep(this.currentStep);
            this.currentStep++;

            if (emitSound && this.activeA >= 0 && this.activeA < this.values.length) {
                playStepTone(this.activeOp, this.values[this.activeA], this.minValue, this.maxValue);
            }
            if (this.currentStep >= this.totalSteps) {
                this.activeOp = -1;
                this.activeA = -1;
                this.activeB = -1;
            }
            return true;
        }

        seek(targetStep) {
            const clamped = Math.max(0, Math.min(this.totalSteps, targetStep));
            const cpIdx = Math.floor(clamped / CHECKPOINT_INTERVAL);
            const cp = this.checkpoints[cpIdx];
            this.values = cp.values.slice();
            this.comparisons = cp.comparisons;
            this.swaps = cp.swaps;
            this.writes = cp.writes;
            this.activeOp = -1;
            this.activeA = -1;
            this.activeB = -1;

            const startIdx = cpIdx * CHECKPOINT_INTERVAL;
            for (let i = startIdx; i < clamped; i++) {
                this.applyOneStep(i);
            }
            this.currentStep = clamped;
            if (clamped === 0 || clamped >= this.totalSteps) {
                this.activeOp = -1;
                this.activeA = -1;
                this.activeB = -1;
            }
        }
    }

    // ==================== CANVAS RENDERER ====================
    function getThemeColors() {
        const cs = getComputedStyle(document.documentElement);
        return {
            bg: cs.getPropertyValue("--canvas-bg").trim(),
            grid: cs.getPropertyValue("--canvas-grid").trim(),
            defaultBar: cs.getPropertyValue("--bar-default").trim(),
            compare: cs.getPropertyValue("--compare").trim(),
            swap: cs.getPropertyValue("--swap").trim(),
            write: cs.getPropertyValue("--write").trim(),
            sorted: cs.getPropertyValue("--sorted").trim(),
            textMuted: cs.getPropertyValue("--text-muted").trim(),
        };
    }

    function drawBarsCanvas(canvas, player) {
        if (!canvas || !player) return;
        const rect = canvas.getBoundingClientRect();
        if (rect.width === 0 || rect.height === 0) return;

        const dpr = Math.min(window.devicePixelRatio || 1, 2);
        const w = Math.floor(rect.width * dpr);
        const h = Math.floor(rect.height * dpr);
        if (canvas.width !== w || canvas.height !== h) {
            canvas.width = w;
            canvas.height = h;
        }

        const ctx = canvas.getContext("2d");
        ctx.save();
        ctx.scale(dpr, dpr);

        const width = rect.width;
        const height = rect.height;
        const colors = getThemeColors();

        ctx.fillStyle = colors.bg;
        ctx.fillRect(0, 0, width, height);

        const arr = player.values;
        const n = arr.length;
        if (n === 0) {
            ctx.fillStyle = colors.textMuted;
            ctx.font = "13px Inter, sans-serif";
            ctx.textAlign = "center";
            ctx.fillText("Empty array — trivially sorted", width / 2, height / 2);
            ctx.restore();
            return;
        }

        const padX = 14;
        const padTop = 22;
        const padBottom = 18;
        const plotW = Math.max(1, width - padX * 2);
        const plotH = Math.max(1, height - padTop - padBottom);

        const hasNegatives = player.minValue < 0;
        const maxPositive = Math.max(1, player.maxValue);
        const minNegative = Math.min(0, player.minValue);
        const totalSpan = hasNegatives ? (maxPositive - minNegative) : Math.max(1, player.maxValue);

        const zeroY = hasNegatives
            ? padTop + (maxPositive / totalSpan) * plotH
            : padTop + plotH;

        // Subtle horizontal grid lines
        ctx.strokeStyle = colors.grid;
        ctx.lineWidth = 1;
        for (let g = 1; g <= 3; g++) {
            const gy = padTop + (plotH * g) / 4;
            ctx.beginPath();
            ctx.moveTo(padX, gy);
            ctx.lineTo(width - padX, gy);
            ctx.stroke();
        }

        // Zero baseline when negatives exist
        if (hasNegatives) {
            ctx.save();
            ctx.setLineDash([4, 4]);
            ctx.strokeStyle = colors.textMuted;
            ctx.globalAlpha = 0.5;
            ctx.beginPath();
            ctx.moveTo(padX, zeroY);
            ctx.lineTo(width - padX, zeroY);
            ctx.stroke();
            ctx.restore();
        }

        const slotW = plotW / n;
        const gap = n > 120 ? 0.5 : (n > 60 ? 1 : 2);
        const barW = Math.max(1, slotW - gap);
        const finished = player.isFinished() && !player.data.stats.truncated;
        const showLabels = n <= 26 && slotW >= 18;
        const radius = barW >= 6 ? Math.min(4, barW * 0.28) : 0;

        for (let i = 0; i < n; i++) {
            const val = arr[i];
            let barColor = finished ? colors.sorted : colors.defaultBar;

            if (!finished && (i === player.activeA || i === player.activeB)) {
                if (player.activeOp === 0) barColor = colors.compare;
                else if (player.activeOp === 1) barColor = colors.swap;
                else if (player.activeOp === 2) barColor = colors.write;
            }

            const x = padX + i * slotW + gap * 0.5;
            let y, bh;
            if (hasNegatives) {
                const scaled = (val / totalSpan) * plotH;
                if (scaled >= 0) {
                    bh = Math.max(2, scaled);
                    y = zeroY - bh;
                } else {
                    bh = Math.max(2, -scaled);
                    y = zeroY;
                }
            } else {
                const ratio = totalSpan > 0 ? val / totalSpan : 0;
                bh = Math.max(3, ratio * plotH);
                y = zeroY - bh;
            }

            ctx.fillStyle = barColor;
            if (radius > 0 && bh > radius * 2) {
                ctx.beginPath();
                if (val >= 0) {
                    ctx.moveTo(x, y + bh);
                    ctx.lineTo(x, y + radius);
                    ctx.quadraticCurveTo(x, y, x + radius, y);
                    ctx.lineTo(x + barW - radius, y);
                    ctx.quadraticCurveTo(x + barW, y, x + barW, y + radius);
                    ctx.lineTo(x + barW, y + bh);
                } else {
                    ctx.moveTo(x, y);
                    ctx.lineTo(x + barW, y);
                    ctx.lineTo(x + barW, y + bh - radius);
                    ctx.quadraticCurveTo(x + barW, y + bh, x + barW - radius, y + bh);
                    ctx.lineTo(x + radius, y + bh);
                    ctx.quadraticCurveTo(x, y + bh, x, y + bh - radius);
                }
                ctx.closePath();
                ctx.fill();
            } else {
                ctx.fillRect(x, y, barW, bh);
            }

            if (showLabels) {
                ctx.fillStyle = colors.textMuted;
                ctx.font = "10.5px 'JetBrains Mono', monospace";
                ctx.textAlign = "center";
                const labelY = val >= 0 ? Math.max(12, y - 5) : Math.min(height - 4, y + bh + 12);
                ctx.fillText(String(val), x + barW / 2, labelY);
            }
        }

        ctx.restore();
    }

    // ==================== MAIN VISUALIZER CONTROLLER ====================
    function stopMainLoop() {
        if (state.player && state.player.rafId) {
            cancelAnimationFrame(state.player.rafId);
            state.player.rafId = null;
        }
        if (state.player) {
            state.player.playing = false;
        }
        updatePlayButtonUI();
    }

    function updatePlayButtonUI() {
        const playing = Boolean(state.player && state.player.playing);
        els.playPauseIcon.textContent = playing ? "❚❚" : "▶";
        els.playPauseLabel.textContent = playing ? "Pause" : (state.player && state.player.isFinished() ? "Replay" : "Play");
    }

    function renderMainState() {
        const p = state.player;
        if (!p) return;

        drawBarsCanvas(els.vizCanvas, p);

        const stats = p.data.stats;
        els.statComparisons.textContent = formatNumber(p.comparisons);
        els.statComparisonsTotal.textContent = `of ${formatNumber(stats.comparisons)}`;
        els.statSwaps.textContent = formatNumber(p.swaps);
        els.statSwapsTotal.textContent = `of ${formatNumber(stats.swaps)}`;
        els.statWrites.textContent = formatNumber(p.writes);
        els.statWritesTotal.textContent = `of ${formatNumber(stats.writes)}`;
        els.statNativeTime.textContent = formatTimeUs(stats.nativeTimeUs);

        els.stepScrubber.max = String(p.totalSteps);
        els.stepScrubber.value = String(p.currentStep);
        els.stepReadout.textContent = `${formatNumber(p.currentStep)} / ${formatNumber(p.totalSteps)}`;

        if (p.isFinished()) {
            els.opStatusPill.textContent = stats.truncated ? "Trace cap reached (full sort verified)" : "Sorted";
        } else if (p.currentStep === 0) {
            els.opStatusPill.textContent = "Ready";
        } else if (p.activeOp === 0) {
            els.opStatusPill.textContent = `Compare [${p.activeA}] & [${p.activeB}]`;
        } else if (p.activeOp === 1) {
            els.opStatusPill.textContent = `Swap [${p.activeA}] ↔ [${p.activeB}]`;
        } else if (p.activeOp === 2) {
            els.opStatusPill.textContent = `Write [${p.activeA}] = ${p.values[p.activeA]}`;
        }
    }

    function startMainLoop() {
        const p = state.player;
        if (!p) return;
        if (p.isFinished()) {
            p.seek(0);
        }
        p.playing = true;
        p.lastTs = performance.now();
        p.accumulator = 0;
        updatePlayButtonUI();

        const tick = (ts) => {
            if (!p.playing || state.player !== p) return;
            const dt = Math.min(0.08, (ts - p.lastTs) / 1000);
            p.lastTs = ts;
            p.accumulator += dt * state.speedStepsPerSec;

            const stepsToAdvance = Math.floor(p.accumulator);
            if (stepsToAdvance > 0) {
                p.accumulator -= stepsToAdvance;
                const cap = Math.min(stepsToAdvance, 250);
                for (let i = 0; i < cap; i++) {
                    const isLast = i === cap - 1;
                    if (!p.stepForward(isLast)) break;
                }
                renderMainState();
            }

            if (p.isFinished()) {
                p.playing = false;
                p.rafId = null;
                renderMainState();
                updatePlayButtonUI();
                return;
            }
            p.rafId = requestAnimationFrame(tick);
        };

        p.rafId = requestAnimationFrame(tick);
    }

    function updateAlgoMetadataUI() {
        const meta = state.algoMap.get(state.selectedAlgo);
        if (!meta) return;

        els.algoTitle.textContent = meta.name;
        els.algoCategory.textContent = meta.category;
        els.algoDescription.textContent = meta.description;
        els.metaBest.textContent = meta.best;
        els.metaAvg.textContent = meta.average;
        els.metaWorst.textContent = meta.worst;
        els.metaSpace.textContent = meta.space;
        els.metaStable.textContent = meta.stable ? "Yes" : "No";

        for (const btn of els.algoList.querySelectorAll(".algo-item")) {
            btn.classList.toggle("active", btn.dataset.id === state.selectedAlgo);
        }
    }

    async function fetchAndVisualize(autoPlay = true) {
        stopMainLoop();
        showError("");
        updateAlgoMetadataUI();

        const seq = ++state.requestSeq;
        els.opStatusPill.textContent = "Executing C++…";

        try {
            const data = await apiFetch("/api/sort", {
                method: "POST",
                body: JSON.stringify({
                    algorithm: state.selectedAlgo,
                    array: state.baseArray,
                }),
            });
            if (seq !== state.requestSeq) return;

            els.verifiedBadge.classList.toggle("hidden", !data.verified);
            els.truncatedBadge.classList.toggle("hidden", !data.stats.truncated);

            state.player = new TracePlayer(data);
            renderMainState();
            updatePlayButtonUI();

            if (autoPlay && state.player.totalSteps > 0) {
                startMainLoop();
            }
        } catch (err) {
            if (seq !== state.requestSeq) return;
            els.opStatusPill.textContent = "Error";
            showError(`C++ backend error: ${err.message}`);
        }
    }

    function regenerateBaseArray(autoPlay = true) {
        const minV = Number.parseInt(els.minValInput.value, 10);
        const maxV = Number.parseInt(els.maxValInput.value, 10);
        state.minVal = Number.isFinite(minV) ? Math.max(-100000, Math.min(100000, minV)) : 5;
        state.maxVal = Number.isFinite(maxV) ? Math.max(-100000, Math.min(100000, maxV)) : 180;
        if (state.minVal >= state.maxVal) {
            state.maxVal = state.minVal + 10;
            els.maxValInput.value = String(state.maxVal);
        }

        state.baseArray = generateDataset(state.size, state.minVal, state.maxVal, state.preset);
        els.compareSizeLabel.textContent = String(state.baseArray.length);
        fetchAndVisualize(autoPlay);
    }

    // ==================== COMPARE & BENCHMARK ====================
    function stopRaceLoop() {
        state.racePlaying = false;
        if (state.raceRafId) {
            cancelAnimationFrame(state.raceRafId);
            state.raceRafId = null;
        }
        els.racePlayPauseBtn.textContent = "Play";
    }

    function renderRaceSide(player, canvas, stateEl, cmpEl, swpEl, stepEl, progEl, timeEl) {
        if (!player) return;
        drawBarsCanvas(canvas, player);
        cmpEl.textContent = formatNumber(player.comparisons);
        swpEl.textContent = formatNumber(player.swaps);
        stepEl.textContent = `${formatNumber(player.currentStep)} / ${formatNumber(player.totalSteps)}`;
        timeEl.textContent = formatTimeUs(player.data.stats.nativeTimeUs);

        const pct = player.totalSteps === 0 ? 100 : Math.min(100, (player.currentStep / player.totalSteps) * 100);
        progEl.style.width = `${pct.toFixed(1)}%`;
        progEl.classList.toggle("done", player.isFinished());

        if (player.isFinished()) {
            stateEl.textContent = "Finished";
            stateEl.className = "badge success";
        } else if (state.racePlaying) {
            stateEl.textContent = "Running";
            stateEl.className = "badge neutral";
        } else {
            stateEl.textContent = "Paused";
            stateEl.className = "badge neutral";
        }
    }

    function renderRaceBoth() {
        renderRaceSide(
            state.raceA, els.raceCanvasA, els.raceStateA,
            els.raceCmpA, els.raceSwpA, els.raceStepA, els.raceProgressA, els.raceTimeA
        );
        renderRaceSide(
            state.raceB, els.raceCanvasB, els.raceStateB,
            els.raceCmpB, els.raceSwpB, els.raceStepB, els.raceProgressB, els.raceTimeB
        );
    }

    function startRaceLoop() {
        if (!state.raceA || !state.raceB) return;
        if (state.raceA.isFinished() && state.raceB.isFinished()) {
            state.raceA.seek(0);
            state.raceB.seek(0);
        }
        state.racePlaying = true;
        state.raceLastTs = performance.now();
        state.raceAccA = 0;
        state.raceAccB = 0;
        els.racePlayPauseBtn.disabled = false;
        els.raceRestartBtn.disabled = false;
        els.racePlayPauseBtn.textContent = "Pause";

        const tick = (ts) => {
            if (!state.racePlaying) return;
            const dt = Math.min(0.08, (ts - state.raceLastTs) / 1000);
            state.raceLastTs = ts;
            const deltaSteps = dt * state.raceSpeedStepsPerSec;

            state.raceAccA += deltaSteps;
            state.raceAccB += deltaSteps;
            const stepsA = Math.min(250, Math.floor(state.raceAccA));
            const stepsB = Math.min(250, Math.floor(state.raceAccB));
            state.raceAccA -= stepsA;
            state.raceAccB -= stepsB;

            for (let i = 0; i < stepsA; i++) {
                if (!state.raceA.stepForward(false)) break;
            }
            for (let i = 0; i < stepsB; i++) {
                if (!state.raceB.stepForward(false)) break;
            }

            renderRaceBoth();

            if (state.raceA.isFinished() && state.raceB.isFinished()) {
                stopRaceLoop();
                els.racePlayPauseBtn.textContent = "Replay";
                return;
            }
            state.raceRafId = requestAnimationFrame(tick);
        };

        state.raceRafId = requestAnimationFrame(tick);
    }

    async function runRace() {
        stopRaceLoop();
        showError("");
        const idA = els.raceSelectA.value;
        const idB = els.raceSelectB.value;
        els.raceTitleA.textContent = state.algoMap.get(idA)?.name || idA;
        els.raceTitleB.textContent = state.algoMap.get(idB)?.name || idB;
        els.raceStateA.textContent = "Loading…";
        els.raceStateB.textContent = "Loading…";

        try {
            const [resA, resB] = await Promise.all([
                apiFetch("/api/sort", { method: "POST", body: JSON.stringify({ algorithm: idA, array: state.baseArray }) }),
                apiFetch("/api/sort", { method: "POST", body: JSON.stringify({ algorithm: idB, array: state.baseArray }) }),
            ]);
            state.raceA = new TracePlayer(resA);
            state.raceB = new TracePlayer(resB);
            renderRaceBoth();
            startRaceLoop();
        } catch (err) {
            showError(`Race error: ${err.message}`);
        }
    }

    function renderBenchmarkResults() {
        const results = state.benchResults;
        if (!results.length) return;

        const metric = state.benchMetric;
        const sorted = [...results].sort((a, b) => a[metric] - b[metric]);
        const maxVal = Math.max(1e-6, ...sorted.map((r) => r[metric]));

        els.benchChart.innerHTML = "";
        for (const r of sorted) {
            const row = document.createElement("div");
            row.className = "bench-bar-row";
            const pct = Math.max(1, (r[metric] / maxVal) * 100);
            const labelVal = metric === "nativeTimeUs" ? formatTimeUs(r[metric]) : formatNumber(r[metric]);
            row.innerHTML = `
                <span>${r.name}</span>
                <div class="bench-bar-track"><div class="bench-bar-fill" style="width:${pct.toFixed(1)}%"></div></div>
                <span class="bench-bar-val">${labelVal}</span>
            `;
            els.benchChart.appendChild(row);
        }

        els.benchTableBody.innerHTML = "";
        for (const r of sorted) {
            const tr = document.createElement("tr");
            tr.innerHTML = `
                <td><strong>${r.name}</strong></td>
                <td class="mono-value">${r.average}</td>
                <td class="num">${formatTimeUs(r.nativeTimeUs)}</td>
                <td class="num">${formatNumber(r.comparisons)}</td>
                <td class="num">${formatNumber(r.swaps)}</td>
                <td class="num">${formatNumber(r.writes)}</td>
                <td><span class="badge ${r.verified ? "success" : "fail"}">${r.verified ? "Verified" : "Failed"}</span></td>
            `;
            els.benchTableBody.appendChild(tr);
        }
    }

    async function runBenchmarkAll() {
        showError("");
        els.runBenchmarkBtn.disabled = true;
        els.runBenchmarkBtn.textContent = "Benchmarking…";
        try {
            const data = await apiFetch("/api/benchmark", {
                method: "POST",
                body: JSON.stringify({ array: state.baseArray }),
            });
            state.benchResults = data.results || [];
            els.benchmarkSubtitle.textContent = `Measured natively in C++ on ${data.size} elements (sorted fastest first).`;
            renderBenchmarkResults();
        } catch (err) {
            showError(`Benchmark error: ${err.message}`);
        } finally {
            els.runBenchmarkBtn.disabled = false;
            els.runBenchmarkBtn.textContent = "Benchmark All 10";
        }
    }

    // ==================== TEST SUITE ====================
    async function runTestSuite() {
        showError("");
        const payload = {};
        const customRaw = els.testCustomInput.value.trim();
        if (customRaw) {
            const parsed = parseCustomArrayText(customRaw);
            if (!parsed.ok) {
                showError(parsed.error);
                return;
            }
            payload.customArray = parsed.array;
        }

        els.runTestsBtn.disabled = true;
        els.runTestsBtn.textContent = "Running C++ Tests…";

        try {
            const data = await apiFetch("/api/test", {
                method: "POST",
                body: JSON.stringify(payload),
            });

            els.testSummaryBanner.classList.remove("hidden");
            els.testSummaryBanner.classList.toggle("failed", !data.allPassed);
            els.testSummaryBadge.textContent = data.allPassed ? "ALL PASS" : "FAILURES";
            els.testSummaryTitle.textContent = `${data.passed} / ${data.total} checks passed`;
            els.testSummarySub.textContent = data.allPassed
                ? "All 10 C++ algorithms matched std::sort across every test case."
                : "One or more algorithm checks mismatched std::sort.";
            els.testSummaryTime.textContent = `${formatTimeUs(data.totalTimeUs)} total`;

            // Render header
            const headRow = document.createElement("tr");
            headRow.innerHTML = `<th>Algorithm</th>` +
                data.caseNames.map((name) => `<th style="text-align:center">${name}</th>`).join("") +
                `<th class="num">Total Time</th>`;
            els.testMatrixHead.innerHTML = "";
            els.testMatrixHead.appendChild(headRow);

            // Render rows
            els.testMatrixBody.innerHTML = "";
            for (const algo of data.algorithms) {
                const tr = document.createElement("tr");
                const caseCells = algo.cases.map((c) => `
                    <td style="text-align:center">
                        <div class="cell-pass">
                            <span class="badge ${c.passed ? "success" : "fail"}">${c.passed ? "PASS" : "FAIL"}</span>
                            <span class="us">${formatTimeUs(c.timeUs)}</span>
                        </div>
                    </td>
                `).join("");
                tr.innerHTML = `
                    <td><strong>${algo.name}</strong></td>
                    ${caseCells}
                    <td class="num">${formatTimeUs(algo.totalTimeUs)}</td>
                `;
                els.testMatrixBody.appendChild(tr);
            }
        } catch (err) {
            showError(`Test suite error: ${err.message}`);
        } finally {
            els.runTestsBtn.disabled = false;
            els.runTestsBtn.textContent = "Run C++ Test Suite";
        }
    }

    // ==================== NAVIGATION & INIT ====================
    function switchView(viewName) {
        state.activeView = viewName;
        for (const tab of document.querySelectorAll(".nav-tab")) {
            const active = tab.dataset.view === viewName;
            tab.classList.toggle("active", active);
            tab.setAttribute("aria-selected", active ? "true" : "false");
        }
        for (const sec of document.querySelectorAll(".view")) {
            sec.classList.toggle("active", sec.id === `view-${viewName}`);
        }
        if (viewName === "visualize" && state.player) {
            requestAnimationFrame(() => renderMainState());
        } else if (viewName === "compare") {
            els.compareSizeLabel.textContent = String(state.baseArray.length);
            if (!state.raceA || !state.raceB) {
                runRace();
            } else {
                requestAnimationFrame(() => renderRaceBoth());
            }
        }
    }

    function bindEvents() {
        // Tabs
        for (const tab of document.querySelectorAll(".nav-tab")) {
            tab.addEventListener("click", () => switchView(tab.dataset.view));
        }

        // Top controls
        els.soundToggle.addEventListener("click", () => {
            state.soundEnabled = !state.soundEnabled;
            els.soundToggle.classList.toggle("active", state.soundEnabled);
            els.soundToggle.setAttribute("aria-pressed", state.soundEnabled ? "true" : "false");
        });

        els.themeToggle.addEventListener("click", () => {
            const root = document.documentElement;
            const next = root.getAttribute("data-theme") === "dark" ? "light" : "dark";
            root.setAttribute("data-theme", next);
            renderMainState();
            renderRaceBoth();
        });

        els.shortcutsBtn.addEventListener("click", () => els.shortcutsModal.classList.remove("hidden"));
        els.closeShortcutsBtn.addEventListener("click", () => els.shortcutsModal.classList.add("hidden"));
        els.shortcutsModal.addEventListener("click", (e) => {
            if (e.target === els.shortcutsModal) els.shortcutsModal.classList.add("hidden");
        });

        // Dataset controls
        els.sizeSlider.addEventListener("input", () => {
            state.size = Number.parseInt(els.sizeSlider.value, 10);
            els.sizeReadout.textContent = String(state.size);
        });
        els.sizeSlider.addEventListener("change", () => regenerateBaseArray(true));

        els.presetGrid.addEventListener("click", (e) => {
            const btn = e.target.closest(".preset-btn");
            if (!btn) return;
            state.preset = btn.dataset.preset;
            for (const b of els.presetGrid.querySelectorAll(".preset-btn")) {
                b.classList.toggle("active", b === btn);
            }
            regenerateBaseArray(true);
        });

        els.minValInput.addEventListener("change", () => regenerateBaseArray(true));
        els.maxValInput.addEventListener("change", () => regenerateBaseArray(true));
        els.shuffleBtn.addEventListener("click", () => regenerateBaseArray(true));
        els.runAgainBtn.addEventListener("click", () => fetchAndVisualize(true));

        els.applyCustomBtn.addEventListener("click", () => {
            const parsed = parseCustomArrayText(els.customArrayInput.value);
            if (!parsed.ok) {
                showError(parsed.error);
                return;
            }
            showError("");
            state.baseArray = parsed.array;
            if (parsed.array.length >= 5 && parsed.array.length <= 200) {
                state.size = parsed.array.length;
                els.sizeSlider.value = String(state.size);
            }
            els.sizeReadout.textContent = String(parsed.array.length);
            els.compareSizeLabel.textContent = String(parsed.array.length);
            fetchAndVisualize(true);
        });
        els.customArrayInput.addEventListener("keydown", (e) => {
            if (e.key === "Enter") els.applyCustomBtn.click();
        });

        // Playback controls
        els.playPauseBtn.addEventListener("click", () => {
            if (!state.player) return;
            if (state.player.playing) stopMainLoop();
            else startMainLoop();
        });

        els.stepBackBtn.addEventListener("click", () => {
            if (!state.player) return;
            stopMainLoop();
            state.player.seek(state.player.currentStep - 1);
            renderMainState();
        });

        els.stepFwdBtn.addEventListener("click", () => {
            if (!state.player) return;
            stopMainLoop();
            state.player.stepForward(true);
            renderMainState();
        });

        els.restartBtn.addEventListener("click", () => {
            if (!state.player) return;
            stopMainLoop();
            state.player.seek(0);
            renderMainState();
            startMainLoop();
        });

        els.skipEndBtn.addEventListener("click", () => {
            if (!state.player) return;
            stopMainLoop();
            state.player.seek(state.player.totalSteps);
            renderMainState();
        });

        els.stepScrubber.addEventListener("input", () => {
            if (!state.player) return;
            stopMainLoop();
            state.player.seek(Number.parseInt(els.stepScrubber.value, 10));
            renderMainState();
        });

        const updateMainSpeed = () => {
            state.speedStepsPerSec = sliderToSpeed(els.speedSlider.value);
            els.speedReadout.textContent = formatSpeed(state.speedStepsPerSec);
        };
        els.speedSlider.addEventListener("input", updateMainSpeed);
        updateMainSpeed();

        // Compare & Benchmark events
        els.compareShuffleBtn.addEventListener("click", () => {
            state.baseArray = generateDataset(state.size, state.minVal, state.maxVal, state.preset);
            els.compareSizeLabel.textContent = String(state.baseArray.length);
            runRace();
            if (state.benchResults.length > 0) runBenchmarkAll();
        });

        els.raceStartBtn.addEventListener("click", () => runRace());
        els.racePlayPauseBtn.addEventListener("click", () => {
            if (state.racePlaying) stopRaceLoop();
            else startRaceLoop();
        });
        els.raceRestartBtn.addEventListener("click", () => {
            if (!state.raceA || !state.raceB) return;
            stopRaceLoop();
            state.raceA.seek(0);
            state.raceB.seek(0);
            renderRaceBoth();
            startRaceLoop();
        });

        const updateRaceSpeed = () => {
            state.raceSpeedStepsPerSec = sliderToSpeed(els.raceSpeedSlider.value);
            els.raceSpeedReadout.textContent = formatSpeed(state.raceSpeedStepsPerSec);
        };
        els.raceSpeedSlider.addEventListener("input", updateRaceSpeed);
        updateRaceSpeed();

        els.runBenchmarkBtn.addEventListener("click", () => runBenchmarkAll());

        els.benchMetricSwitch.addEventListener("click", (e) => {
            const btn = e.target.closest(".pill-btn");
            if (!btn) return;
            state.benchMetric = btn.dataset.metric;
            for (const b of els.benchMetricSwitch.querySelectorAll(".pill-btn")) {
                b.classList.toggle("active", b === btn);
            }
            renderBenchmarkResults();
        });

        // Test suite events
        els.runTestsBtn.addEventListener("click", () => runTestSuite());
        els.testCustomInput.addEventListener("keydown", (e) => {
            if (e.key === "Enter") runTestSuite();
        });

        // Keyboard shortcuts (ignored when typing in inputs)
        document.addEventListener("keydown", (e) => {
            if (e.key === "Escape") {
                els.shortcutsModal.classList.add("hidden");
                return;
            }
            const tag = document.activeElement?.tagName;
            if (tag === "INPUT" || tag === "TEXTAREA" || tag === "SELECT") return;

            if (e.key === "?") {
                els.shortcutsModal.classList.toggle("hidden");
                return;
            }
            if (e.key === "m" || e.key === "M") {
                els.soundToggle.click();
                return;
            }
            if (state.activeView !== "visualize") return;

            if (e.code === "Space") {
                e.preventDefault();
                els.playPauseBtn.click();
            } else if (e.key === "ArrowRight") {
                e.preventDefault();
                els.stepFwdBtn.click();
            } else if (e.key === "ArrowLeft") {
                e.preventDefault();
                els.stepBackBtn.click();
            } else if (e.key === "r" || e.key === "R") {
                els.restartBtn.click();
            } else if (e.key === "n" || e.key === "N") {
                regenerateBaseArray(true);
            } else if (e.key === "+" || e.key === "=") {
                els.speedSlider.value = String(Math.min(100, Number(els.speedSlider.value) + 8));
                els.speedSlider.dispatchEvent(new Event("input"));
            } else if (e.key === "-") {
                els.speedSlider.value = String(Math.max(0, Number(els.speedSlider.value) - 8));
                els.speedSlider.dispatchEvent(new Event("input"));
            } else if (/^[0-9]$/.test(e.key)) {
                const match = state.algorithms.find((a) => a.shortcut === e.key);
                if (match) {
                    state.selectedAlgo = match.id;
                    fetchAndVisualize(true);
                }
            }
        });

        // Responsive canvas redraw on resize
        const ro = new ResizeObserver(() => {
            if (state.activeView === "visualize" && state.player) renderMainState();
            if (state.activeView === "compare") renderRaceBoth();
        });
        ro.observe(els.vizCanvas.parentElement);
        ro.observe(els.raceCanvasA.parentElement);
        ro.observe(els.raceCanvasB.parentElement);
    }

    async function bootstrap() {
        bindEvents();
        try {
            const info = await apiFetch("/api/algorithms");
            state.algorithms = info.algorithms || [];
            state.algoMap.clear();
            for (const algo of state.algorithms) {
                state.algoMap.set(algo.id, algo);
            }

            els.backendStatus.classList.add("online");
            els.backendStatus.querySelector(".status-label").textContent = `${info.backend || "C++ Backend"}`;

            // Populate sidebar algorithm list & compare dropdowns
            els.algoList.innerHTML = "";
            els.raceSelectA.innerHTML = "";
            els.raceSelectB.innerHTML = "";
            for (const algo of state.algorithms) {
                const btn = document.createElement("button");
                btn.className = "algo-item";
                btn.dataset.id = algo.id;
                btn.innerHTML = `
                    <span class="algo-item-left">
                        <span class="shortcut-key">${algo.shortcut}</span>
                        <span class="algo-name">${algo.name}</span>
                    </span>
                    <span class="algo-big-o">${algo.average}</span>
                `;
                btn.addEventListener("click", () => {
                    state.selectedAlgo = algo.id;
                    fetchAndVisualize(true);
                });
                els.algoList.appendChild(btn);

                const optA = new Option(algo.name, algo.id);
                const optB = new Option(algo.name, algo.id);
                els.raceSelectA.add(optA);
                els.raceSelectB.add(optB);
            }

            els.raceSelectA.value = "quick";
            els.raceSelectB.value = "insertion";

            regenerateBaseArray(false);
        } catch (err) {
            els.backendStatus.classList.add("offline");
            els.backendStatus.querySelector(".status-label").textContent = "Backend Offline";
            showError(`Could not connect to C++ backend: ${err.message}`);
        }
    }

    bootstrap();
})();

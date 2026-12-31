/**
 * Numbers Station Audio Synthesizer & OTP CTF Toolkit
 * Built with Web Speech API & Web Audio API
 */

// ==========================================
// Global State & Audio Context Setup
// ==========================================
let audioCtx = null;
let noiseNode = null;
let noiseGainNode = null;
let filterNode = null;
let destinationStreamNode = null;
let mediaRecorder = null;
let recordedChunks = [];
let isPlaying = false;
let isRecording = false;
let animationFrameId = null;
let currentUtterance = null;

// Speech Synthesis reference
const synth = window.speechSynthesis;
let availableVoices = [];

// Accent Configurations Map
const ACCENTS = {
    nz: { lang: 'en-NZ', keywords: ['new zealand', 'nz', 'aotearoa', 'australia', 'au'], selectEl: 'voice-nz', pitchEl: 'pitch-nz', rateEl: 'rate-nz' },
    us: { lang: 'en-US', keywords: ['united states', 'us', 'zira', 'david', 'mark', 'samantha'], selectEl: 'voice-us', pitchEl: 'pitch-us', rateEl: 'rate-us' },
    in: { lang: 'en-IN', keywords: ['india', 'in', 'veena', 'heera', 'ravi'], selectEl: 'voice-in', pitchEl: 'pitch-in', rateEl: 'rate-in' },
    ca: { lang: 'en-CA', keywords: ['canada', 'ca', 'linda', 'heather'], selectEl: 'voice-ca', pitchEl: 'pitch-ca', rateEl: 'rate-ca' }
};

// Map digits/letters to spoken words for numbers station clarity
const DIGIT_WORDS = {
    '0': 'ZERO', '1': 'ONE', '2': 'TWO', '3': 'THREE', '4': 'FOUR',
    '5': 'FIVE', '6': 'SIX', '7': 'SEVEN', '8': 'EIGHT', '9': 'NINER'
};

const NATO_ALPHABET = {
    'A': 'ALPHA', 'B': 'BRAVO', 'C': 'CHARLIE', 'D': 'DELTA', 'E': 'ECHO',
    'F': 'FOXTROT', 'G': 'GOLF', 'H': 'HOTEL', 'I': 'INDIA', 'J': 'JULIETT',
    'K': 'KILO', 'L': 'LIMA', 'M': 'MIKE', 'N': 'NOVEMBER', 'O': 'OSCAR',
    'P': 'PAPA', 'Q': 'QUEBEC', 'R': 'ROMEO', 'S': 'SIERRA', 'T': 'TANGO',
    'U': 'UNIFORM', 'V': 'VICTOR', 'W': 'WHISKEY', 'X': 'XRAY', 'Y': 'YANKEE', 'Z': 'ZULU'
};

// ==========================================
// Initialization & Event Listeners
// ==========================================
document.addEventListener('DOMContentLoaded', () => {
    initVoices();
    initTabSwitching();
    initSliders();
    initOTPEngine();
    initVisualizer();

    // Action Buttons
    document.getElementById('btn-preview').addEventListener('click', () => startBroadcast(false));
    document.getElementById('btn-record-export').addEventListener('click', () => startBroadcast(true));
    document.getElementById('btn-stop').addEventListener('click', stopBroadcast);

    // Voice change updates
    if (synth.onvoiceschanged !== undefined) {
        synth.onvoiceschanged = initVoices;
    }
});

// ==========================================
// Voice & Accent Management
// ==========================================
function initVoices() {
    availableVoices = synth.getVoices();
    if (!availableVoices.length) return;

    // Populate all 4 voice selectors
    Object.keys(ACCENTS).forEach(accentKey => {
        const config = ACCENTS[accentKey];
        const selectEl = document.getElementById(config.selectEl);
        
        // Preserve current selection if user already picked one
        const currentSelected = selectEl.value;
        selectEl.innerHTML = '';

        let bestMatchIndex = -1;

        availableVoices.forEach((voice, index) => {
            const option = document.createElement('option');
            option.value = index;
            option.textContent = `${voice.name} (${voice.lang})`;
            selectEl.appendChild(option);

            // Check for matching locale or voice name keyword
            const voiceLangLower = voice.lang.toLowerCase();
            const voiceNameLower = voice.name.toLowerCase();

            if (voiceLangLower === config.lang.toLowerCase() || voiceLangLower.replace('_', '-').includes(config.lang.toLowerCase())) {
                if (bestMatchIndex === -1) bestMatchIndex = index;
            } else if (config.keywords.some(kw => voiceNameLower.includes(kw))) {
                if (bestMatchIndex === -1) bestMatchIndex = index;
            }
        });

        // Default selection logic
        if (currentSelected && selectEl.querySelector(`option[value="${currentSelected}"]`)) {
            selectEl.value = currentSelected;
        } else if (bestMatchIndex !== -1) {
            selectEl.value = bestMatchIndex;
        } else {
            // Fallback: pick distinct index if possible
            const fallbackIdx = (Object.keys(ACCENTS).indexOf(accentKey) * 2) % availableVoices.length;
            selectEl.value = fallbackIdx;
        }
    });
}

function initSliders() {
    Object.keys(ACCENTS).forEach(key => {
        const pitchInput = document.getElementById(ACCENTS[key].pitchEl);
        const pitchVal = document.getElementById(`${ACCENTS[key].pitchEl}-val`);
        pitchInput.addEventListener('input', () => pitchVal.textContent = pitchInput.value);

        const rateInput = document.getElementById(ACCENTS[key].rateEl);
        const rateVal = document.getElementById(`${ACCENTS[key].rateEl}-val`);
        rateInput.addEventListener('input', () => rateVal.textContent = rateInput.value);
    });

    const pauseInput = document.getElementById('digit-pause');
    const pauseVal = document.getElementById('digit-pause-val');
    pauseInput.addEventListener('input', () => pauseVal.textContent = `${pauseInput.value}s`);
}

function initTabSwitching() {
    const tabBtns = document.querySelectorAll('.tab-btn');
    tabBtns.forEach(btn => {
        btn.addEventListener('click', () => {
            document.querySelectorAll('.tab-btn').forEach(b => b.classList.remove('active'));
            document.querySelectorAll('.tab-content').forEach(c => c.classList.remove('active'));
            
            btn.classList.add('active');
            document.getElementById(btn.dataset.tab).classList.add('active');
        });
    });
}

// ==========================================
// One-Time Pad (OTP) Cipher Generator (Hex NATO Modulo 16 & Modulo 26)
// ==========================================
const HEX_CHARS = '0123456789ABCDEF';

function initOTPEngine() {
    const modeSelect = document.getElementById('otp-mode');
    const groupPlaintext = document.getElementById('group-plaintext');
    const groupHexLen = document.getElementById('group-hex-len');

    modeSelect.addEventListener('change', () => {
        if (modeSelect.value === 'hex-random') {
            groupPlaintext.style.display = 'none';
            groupHexLen.style.display = 'flex';
        } else {
            groupPlaintext.style.display = 'flex';
            groupHexLen.style.display = 'none';
        }
    });

    document.getElementById('btn-gen-key').addEventListener('click', () => {
        const mode = modeSelect.value;
        let len = 32;

        if (mode === 'hex-random') {
            len = parseInt(document.getElementById('otp-hex-length').value) || 32;
        } else if (mode === 'hex-nato') {
            const raw = document.getElementById('otp-plaintext').value.trim();
            // 2 hex nybbles per ASCII char
            len = raw.replace(/[^A-Fa-f0-9]/g, '').length || (raw.length * 2);
        } else {
            const raw = document.getElementById('otp-plaintext').value.replace(/[^A-Za-z]/g, '');
            len = raw.length || 15;
        }

        let randomKey = '';
        for (let i = 0; i < len; i++) {
            if (mode === 'mod26') {
                randomKey += String.fromCharCode(65 + Math.floor(Math.random() * 26));
            } else {
                randomKey += HEX_CHARS[Math.floor(Math.random() * 16)];
            }
        }
        document.getElementById('otp-key').value = randomKey;
    });

    document.getElementById('btn-encode-otp').addEventListener('click', () => {
        const mode = modeSelect.value;
        let hexNybbles = [];
        let key = document.getElementById('otp-key').value.toUpperCase().replace(/\s+/g, '');

        if (mode === 'hex-random') {
            const reqLen = parseInt(document.getElementById('otp-hex-length').value) || 32;
            let randomHexStr = '';
            for (let i = 0; i < reqLen; i++) {
                randomHexStr += HEX_CHARS[Math.floor(Math.random() * 16)];
            }
            for (let char of randomHexStr) {
                hexNybbles.push(parseInt(char, 16));
            }
        } else if (mode === 'hex-nato') {
            const plaintext = document.getElementById('otp-plaintext').value.trim();
            if (!plaintext) {
                alert('Please enter a secret message to encode.');
                return;
            }

            // Check if user entered raw Hex or ASCII text
            const cleanHex = plaintext.replace(/[^A-Fa-f0-9]/g, '');
            if (cleanHex.length === plaintext.replace(/\s+/g, '').length && cleanHex.length % 2 === 0) {
                // Raw Hex input
                for (let char of cleanHex.toUpperCase()) {
                    hexNybbles.push(parseInt(char, 16));
                }
            } else {
                // ASCII text -> Convert each char to 2 Hex nybbles
                for (let i = 0; i < plaintext.length; i++) {
                    const code = plaintext.charCodeAt(i);
                    hexNybbles.push((code >> 4) & 0xF);
                    hexNybbles.push(code & 0xF);
                }
            }
        }

        if (mode === 'hex-nato' || mode === 'hex-random') {
            // Auto-generate key if needed
            if (key.length < hexNybbles.length) {
                let addLen = hexNybbles.length - key.length;
                for (let i = 0; i < addLen; i++) {
                    key += HEX_CHARS[Math.floor(Math.random() * 16)];
                }
                document.getElementById('otp-key').value = key;
            }

            // Modulo 16 OTP Calculation
            let cipherHexChars = [];
            for (let i = 0; i < hexNybbles.length; i++) {
                let pVal = hexNybbles[i];
                let kVal = parseInt(key[i] || '0', 16);
                let cVal = (pVal + kVal) % 16;
                cipherHexChars.push(HEX_CHARS[cVal]);
            }

            // Format into 4-character Hex blocks (e.g. 4C9A 0E7F)
            let formattedStr = '';
            for (let i = 0; i < cipherHexChars.length; i += 4) {
                formattedStr += cipherHexChars.slice(i, i + 4).join('') + ' ';
            }
            formattedStr = formattedStr.trim();

            // Format NATO Phonetic preview string
            let phoneticStr = parseTextToSpeechWords(formattedStr);

            document.getElementById('otp-ciphertext-out').textContent = formattedStr;
            document.getElementById('otp-phonetic-out').textContent = `NATO Phonetic Speech: ${phoneticStr}`;
            document.getElementById('otp-result-container').classList.remove('hidden');

        } else if (mode === 'mod26') {
            let plaintext = document.getElementById('otp-plaintext').value.replace(/[^A-Za-z]/g, '').toUpperCase();
            if (!plaintext) {
                alert('Please enter a secret message to encode.');
                return;
            }

            if (key.length < plaintext.length) {
                let addLen = plaintext.length - key.length;
                for (let i = 0; i < addLen; i++) {
                    key += String.fromCharCode(65 + Math.floor(Math.random() * 26));
                }
                document.getElementById('otp-key').value = key;
            }

            let cipherDigits = [];
            for (let i = 0; i < plaintext.length; i++) {
                let pVal = plaintext.charCodeAt(i) - 65;
                let kVal = (key.charCodeAt(i) || 65) - 65;
                let cVal = (pVal + kVal) % 26;
                cipherDigits.push(cVal < 10 ? '0' + cVal : '' + cVal);
            }

            let formattedStr = '';
            for (let i = 0; i < cipherDigits.length; i += 5) {
                formattedStr += cipherDigits.slice(i, i + 5).join('') + ' ';
            }
            formattedStr = formattedStr.trim();

            document.getElementById('otp-ciphertext-out').textContent = formattedStr;
            document.getElementById('otp-phonetic-out').textContent = `Spoken Digits: ${parseTextToSpeechWords(formattedStr)}`;
            document.getElementById('otp-result-container').classList.remove('hidden');
        }
    });

    document.getElementById('btn-use-otp-payload').addEventListener('click', () => {
        const cipherStr = document.getElementById('otp-ciphertext-out').textContent;
        document.getElementById('message-input').value = cipherStr;
        
        // Switch tab back to direct input
        document.querySelector('[data-tab="direct-input"]').click();
    });
}

// ==========================================
// Web Audio API Atmosphere Engine
// ==========================================
function initAudioContext() {
    if (!audioCtx) {
        audioCtx = new (window.AudioContext || window.webkitAudioContext)();
    }
    if (audioCtx.state === 'suspended') {
        audioCtx.resume();
    }
}

function startRadioAtmosphere() {
    initAudioContext();

    // Create Noise Buffer (Pink / Radio Static)
    const bufferSize = audioCtx.sampleRate * 2;
    const noiseBuffer = audioCtx.createBuffer(1, bufferSize, audioCtx.sampleRate);
    const output = noiseBuffer.getChannelData(0);

    let b0 = 0, b1 = 0, b2 = 0, b3 = 0, b4 = 0, b5 = 0, b6 = 0;
    for (let i = 0; i < bufferSize; i++) {
        let white = Math.random() * 2 - 1;
        b0 = 0.99886 * b0 + white * 0.0555179;
        b1 = 0.99332 * b1 + white * 0.0750759;
        b2 = 0.96900 * b2 + white * 0.1538520;
        b3 = 0.86650 * b3 + white * 0.3104856;
        b4 = 0.55000 * b4 + white * 0.5329522;
        b5 = -0.7616 * b5 - white * 0.0168980;
        output[i] = b0 + b1 + b2 + b3 + b4 + b5 + b6 + white * 0.5362;
        output[i] *= 0.11; // scale down
        b6 = white * 0.115926;
    }

    noiseNode = audioCtx.createBufferSource();
    noiseNode.buffer = noiseBuffer;
    noiseNode.loop = true;

    // Filter Node (Shortwave AM Bandpass)
    const filterType = document.getElementById('radio-filter').value;
    filterNode = audioCtx.createBiquadFilter();

    if (filterType === 'vintage-am') {
        filterNode.type = 'bandpass';
        filterNode.frequency.value = 1600; // center frequency
        filterNode.Q.value = 0.8;
    } else if (filterType === 'telephone') {
        filterNode.type = 'bandpass';
        filterNode.frequency.value = 1800;
        filterNode.Q.value = 1.8;
    } else {
        filterNode.type = 'allpass';
    }

    noiseGainNode = audioCtx.createGain();
    const noiseVol = parseFloat(document.getElementById('noise-level').value);
    noiseGainNode.gain.setValueAtTime(noiseVol, audioCtx.currentTime);

    noiseNode.connect(filterNode);
    filterNode.connect(noiseGainNode);
    noiseGainNode.connect(audioCtx.destination);

    // Also connect to recording stream node if present
    if (destinationStreamNode) {
        noiseGainNode.connect(destinationStreamNode);
    }

    noiseNode.start();
}

function stopRadioAtmosphere() {
    if (noiseNode) {
        try { noiseNode.stop(); } catch(e){}
        noiseNode.disconnect();
        noiseNode = null;
    }
}

// Play Preamble Chimes / Tuning Whistle
function playPreambleSignal() {
    return new Promise((resolve) => {
        const preambleType = document.getElementById('preamble-signal').value;
        if (preambleType === 'none' || !isPlaying) {
            resolve();
            return;
        }

        initAudioContext();
        const now = audioCtx.currentTime;

        if (preambleType === 'chime') {
            // Cold War 4-note bell melody (Lincolnshire Poacher style)
            const notes = [523.25, 659.25, 783.99, 1046.50]; // C5, E5, G5, C6
            notes.forEach((freq, idx) => {
                const osc = audioCtx.createOscillator();
                const gNode = audioCtx.createGain();

                osc.type = 'sine';
                osc.frequency.value = freq;

                const noteTime = now + (idx * 0.4);
                gNode.gain.setValueAtTime(0.3, noteTime);
                gNode.gain.exponentialRampToValueAtTime(0.001, noteTime + 0.35);

                osc.connect(gNode);
                gNode.connect(filterNode || audioCtx.destination);
                if (destinationStreamNode) gNode.connect(destinationStreamNode);

                osc.start(noteTime);
                osc.stop(noteTime + 0.4);
            });

            setTimeout(resolve, (notes.length * 0.4 + 0.3) * 1000);

        } else if (preambleType === 'tuning-whistle') {
            // Heterodyne sweep whistle
            const osc = audioCtx.createOscillator();
            const gNode = audioCtx.createGain();

            osc.type = 'sine';
            osc.frequency.setValueAtTime(2200, now);
            osc.frequency.exponentialRampToValueAtTime(800, now + 1.2);

            gNode.gain.setValueAtTime(0.2, now);
            gNode.gain.linearRampToValueAtTime(0.01, now + 1.2);

            osc.connect(gNode);
            gNode.connect(filterNode || audioCtx.destination);
            if (destinationStreamNode) gNode.connect(destinationStreamNode);

            osc.start(now);
            osc.stop(now + 1.2);

            setTimeout(resolve, 1300);

        } else if (preambleType === 'beeps') {
            // Morse-style sequence
            for (let i = 0; i < 5; i++) {
                const osc = audioCtx.createOscillator();
                const gNode = audioCtx.createGain();

                osc.type = 'sine';
                osc.frequency.value = 1000;

                const noteTime = now + (i * 0.25);
                gNode.gain.setValueAtTime(0.3, noteTime);
                gNode.gain.setValueAtTime(0, noteTime + 0.12);

                osc.connect(gNode);
                gNode.connect(filterNode || audioCtx.destination);
                if (destinationStreamNode) gNode.connect(destinationStreamNode);

                osc.start(noteTime);
                osc.stop(noteTime + 0.15);
            }

            setTimeout(resolve, 1400);
        }
    });
}

// ==========================================
// Speech Orchestration & Accent Rotation
// ==========================================
function parsePayload() {
    const rawCallsign = document.getElementById('station-callsign').value.trim();
    const rawMessage = document.getElementById('message-input').value.trim();
    const groupSize = document.getElementById('group-size').value;
    const repeatCount = parseInt(document.getElementById('repeat-count').value);

    // Initial prompt read directly without NATO encoding (e.g. "This one goes out to Agent 4 7 0")
    const callsignText = rawCallsign;

    // Format raw message hex payload into blocks
    let cleanedMsg = rawMessage.replace(/\s+/g, '').toUpperCase();
    let blocks = [];

    if (groupSize !== 'raw' && !isNaN(parseInt(groupSize))) {
        const size = parseInt(groupSize);
        for (let i = 0; i < cleanedMsg.length; i += size) {
            blocks.push(cleanedMsg.substr(i, size));
        }
    } else {
        // Raw split by whitespace lines or spaces
        blocks = rawMessage.split(/\s+/).filter(b => b.length > 0);
    }

    // Only encode the Hex message payload into spoken NATO Phonetics (0-9 -> ZERO..NINER, A-F -> ALPHA..FOXTROT)
    const spokenBlocks = blocks.map(block => parseTextToSpeechWords(block));

    return {
        callsign: callsignText,
        blocks: spokenBlocks,
        rawBlocks: blocks,
        repeatCount: repeatCount
    };
}

function parseTextToSpeechWords(str) {
    let result = [];
    const upper = str.toUpperCase();
    for (let char of upper) {
        if (DIGIT_WORDS[char]) {
            result.push(DIGIT_WORDS[char]);
        } else if (NATO_ALPHABET[char]) {
            result.push(NATO_ALPHABET[char]);
        } else if (char.match(/[A-Z0-9]/)) {
            result.push(char);
        }
    }
    return result.join(' ');
}

// Accent Selection Engine
const ACCENT_KEYS = ['nz', 'us', 'in', 'ca'];

function getVoiceConfigForBlock(blockIndex, repeatIndex, digitIndex, totalDigits) {
    const mode = document.getElementById('rotation-mode').value;
    let selectedKey = 'nz';

    if (mode === 'per-block') {
        selectedKey = ACCENT_KEYS[blockIndex % ACCENT_KEYS.length];
    } else if (mode === 'per-repeat') {
        selectedKey = ACCENT_KEYS[repeatIndex % ACCENT_KEYS.length];
    } else if (mode === 'random') {
        selectedKey = ACCENT_KEYS[Math.floor(Math.random() * ACCENT_KEYS.length)];
    } else if (mode === 'per-digit') {
        selectedKey = ACCENT_KEYS[(blockIndex + digitIndex) % ACCENT_KEYS.length];
    }

    const config = ACCENTS[selectedKey];
    const selectEl = document.getElementById(config.selectEl);
    const voiceObj = availableVoices[selectEl.value] || availableVoices[0];
    const pitch = parseFloat(document.getElementById(config.pitchEl).value);
    const rate = parseFloat(document.getElementById(config.rateEl).value);

    return {
        voice: voiceObj,
        pitch: pitch,
        rate: rate,
        accentName: selectedKey.toUpperCase()
    };
}

// Speak single item or block with specific accent config
function speakPhrase(text, voiceConfig) {
    return new Promise((resolve) => {
        if (!isPlaying) {
            resolve();
            return;
        }

        synth.cancel(); // Clear any hanging utterances

        const utterance = new SpeechSynthesisUtterance(text);
        if (voiceConfig.voice) utterance.voice = voiceConfig.voice;
        utterance.pitch = voiceConfig.pitch;
        utterance.rate = voiceConfig.rate;

        currentUtterance = utterance;

        utterance.onend = () => {
            currentUtterance = null;
            resolve();
        };

        utterance.onerror = (e) => {
            console.warn('Speech error:', e);
            currentUtterance = null;
            resolve();
        };

        synth.speak(utterance);
    });
}

function delay(ms) {
    return new Promise(resolve => setTimeout(resolve, ms));
}

// Main Broadcast Engine
async function runBroadcastSequence() {
    updateStatus('STARTING TRANSMISSION PREAMBLE...');
    
    // 1. Play Shortwave Atmosphere & Preamble
    startRadioAtmosphere();
    await playPreambleSignal();

    if (!isPlaying) return;

    const payload = parsePayload();
    const pauseDuration = parseFloat(document.getElementById('digit-pause').value) * 1000;

    // 2. Speak Call Sign / Station ID (Accent 1: NZ / US)
    if (payload.callsign) {
        updateStatus(`TRANSMITTING STATION ID: [${payload.callsign}]`);
        const idConfig = getVoiceConfigForBlock(0, 0, 0, 0);
        await speakPhrase(payload.callsign, idConfig);
        await delay(1200);
    }

    if (!isPlaying) return;

    // 3. Transmit Number Blocks
    for (let r = 0; r < payload.repeatCount; r++) {
        if (!isPlaying) break;
        
        updateStatus(`READING PAYLOAD (PASS ${r + 1} OF ${payload.repeatCount})...`);

        for (let b = 0; b < payload.blocks.length; b++) {
            if (!isPlaying) break;

            const blockText = payload.blocks[b];
            const rawBlock = payload.rawBlocks[b];

            const voiceConfig = getVoiceConfigForBlock(b, r, 0, payload.blocks.length);
            updateStatus(`GROUP ${b + 1}/${payload.blocks.length}: [ ${rawBlock} ] -- VOICE: ${voiceConfig.accentName} (${voiceConfig.voice ? voiceConfig.voice.name : 'Default'})`);

            // Speak group
            await speakPhrase(blockText, voiceConfig);

            // Pause between groups
            if (isPlaying && b < payload.blocks.length - 1) {
                await delay(pauseDuration);
            }
        }

        if (isPlaying && r < payload.repeatCount - 1) {
            const repeatOption = document.getElementById('repeat-voice-pitch').value;

            if (repeatOption !== 'none') {
                const pitchVal = parseFloat(repeatOption) || 0.5;
                updateStatus(`ANNOUNCING REPEAT IN LOW PITCHED VOICE (PITCH: ${pitchVal})...`);
                await delay(600);

                if (isPlaying) {
                    // Low-pitched monotone voice for "I REPEAT" announcement
                    const lowVoiceConfig = {
                        voice: availableVoices[0],
                        pitch: pitchVal,
                        rate: 0.8
                    };
                    await speakPhrase('I REPEAT', lowVoiceConfig);
                }
            } else {
                updateStatus('PAUSE BETWEEN REPEATS...');
            }

            if (isPlaying) await delay(1200);
        }
    }

    // 4. Outro / End of Transmission
    if (isPlaying) {
        updateStatus('TRANSMITTING OUTRO: ZERO ZERO ZERO ZERO ZERO (END OF MESSAGE)');
        const outroConfig = getVoiceConfigForBlock(0, 0, 0, 0);
        await speakPhrase('ZERO ZERO ZERO ZERO ZERO OUT', outroConfig);
        await playPreambleSignal();
    }

    // Wrap up broadcast
    stopBroadcast();
}

// ==========================================
// Recording & Audio File Export (WAV/WebM)
// ==========================================
async function startBroadcast(recordMode) {
    if (isPlaying) return;

    isPlaying = true;
    isRecording = recordMode;

    document.getElementById('btn-preview').disabled = true;
    document.getElementById('btn-record-export').disabled = true;
    document.getElementById('btn-stop').disabled = false;
    document.getElementById('export-container').classList.add('hidden');

    initAudioContext();

    if (recordMode) {
        updateStatus('INITIATING AUDIO RECORDING... PLEASE SELECT TAB AUDIO TO SHARE IF PROMPTED');
        
        try {
            // Screen/Tab Audio Capture via MediaDevices
            const stream = await navigator.mediaDevices.getDisplayMedia({
                video: true,
                audio: {
                    echoCancellation: false,
                    noiseSuppression: false,
                    autoGainControl: false
                }
            });

            // We only need the audio track
            const audioTracks = stream.getAudioTracks();
            if (audioTracks.length === 0) {
                alert('No tab/system audio track selected! Please make sure to check "Share tab audio" when recording.');
                stopBroadcast();
                return;
            }

            // Stop video track since we only record audio
            stream.getVideoTracks().forEach(t => t.stop());

            const recordStream = new MediaStream([audioTracks[0]]);
            recordedChunks = [];

            // Configure MediaRecorder
            let mimeType = 'audio/webm';
            if (MediaRecorder.isTypeSupported('audio/webm;codecs=opus')) {
                mimeType = 'audio/webm;codecs=opus';
            }

            mediaRecorder = new MediaRecorder(recordStream, { mimeType });

            mediaRecorder.ondataavailable = (e) => {
                if (e.data && e.data.size > 0) {
                    recordedChunks.push(e.data);
                }
            };

            mediaRecorder.onstop = exportAudioFile;

            mediaRecorder.start(200);
            updateStatus('RECORDING ACTIVE 🔴 TRANSMITTING NUMBERS STATION...');

        } catch (err) {
            console.warn('Tab audio capture cancelled or unavailable:', err);
            alert('Audio recording setup requires tab audio capture permission. Proceeding with live preview mode.');
            isRecording = false;
        }
    }

    runBroadcastSequence();
}

function stopBroadcast() {
    isPlaying = false;
    synth.cancel();
    stopRadioAtmosphere();

    if (mediaRecorder && mediaRecorder.state !== 'inactive') {
        mediaRecorder.stop();
    }

    document.getElementById('btn-preview').disabled = false;
    document.getElementById('btn-record-export').disabled = false;
    document.getElementById('btn-stop').disabled = true;

    updateStatus('STATUS: IDLE // READY FOR TRANSMISSION');
}

function exportAudioFile() {
    if (!recordedChunks.length) return;

    const blob = new Blob(recordedChunks, { type: 'audio/webm' });
    const audioUrl = URL.createObjectURL(blob);

    const player = document.getElementById('export-audio-player');
    const downloadBtn = document.getElementById('download-link');

    player.src = audioUrl;
    downloadBtn.href = audioUrl;
    downloadBtn.download = `numbers_station_${Date.now()}.webm`;

    document.getElementById('export-container').classList.remove('hidden');
    updateStatus('RECORDING COMPLETED! AUDIO FILE EXPORTED BELOW.');
}

// ==========================================
// Oscilloscope & Visualizer
// ==========================================
function initVisualizer() {
    const canvas = document.getElementById('oscilloscope');
    const canvasCtx = canvas.getContext('2d');

    function draw() {
        animationFrameId = requestAnimationFrame(draw);

        const width = canvas.width;
        const height = canvas.height;

        canvasCtx.fillStyle = '#040609';
        canvasCtx.fillRect(0, 0, width, height);

        // Draw grid lines
        canvasCtx.strokeStyle = 'rgba(255, 176, 0, 0.1)';
        canvasCtx.lineWidth = 1;

        for (let x = 0; x < width; x += 40) {
            canvasCtx.beginPath();
            canvasCtx.moveTo(x, 0);
            canvasCtx.lineTo(x, height);
            canvasCtx.stroke();
        }
        for (let y = 0; y < height; y += 20) {
            canvasCtx.beginPath();
            canvasCtx.moveTo(0, y);
            canvasCtx.lineTo(width, y);
            canvasCtx.stroke();
        }

        // Animated sine / noise waveform when active
        canvasCtx.beginPath();
        canvasCtx.lineWidth = 2;
        canvasCtx.strokeStyle = isPlaying ? '#00ff66' : 'rgba(0, 255, 102, 0.2)';

        const sliceWidth = width / 100;
        let x = 0;
        const time = Date.now() * 0.005;

        for (let i = 0; i < 100; i++) {
            let yVal = height / 2;

            if (isPlaying) {
                const freq = 0.1;
                const amp = (noiseGainNode ? noiseGainNode.gain.value * 80 : 20) + (currentUtterance ? 25 : 5);
                yVal += Math.sin(i * freq + time) * amp * (Math.random() * 0.4 + 0.8);
            }

            if (i === 0) {
                canvasCtx.moveTo(x, yVal);
            } else {
                canvasCtx.lineTo(x, yVal);
            }

            x += sliceWidth;
        }

        canvasCtx.stroke();
    }

    draw();
}

function updateStatus(msg) {
    const statusEl = document.getElementById('status-display');
    if (statusEl) statusEl.textContent = msg;
}

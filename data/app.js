// State
let isCapturing = false;
let captureInterval = null;
let capturedPulses = 0;

const apiBase = (() => {
    const params = new URLSearchParams(window.location.search);
    const fromQuery = params.get('api');
    if (fromQuery && fromQuery.length > 0) {
        localStorage.setItem('rfApiBase', fromQuery);
        return fromQuery.replace(/\/$/, '');
    }

    const fromStorage = localStorage.getItem('rfApiBase');
    if (fromStorage && fromStorage.length > 0) {
        return fromStorage.replace(/\/$/, '');
    }

    return '';
})();

// DOM Elements
const btnCapture = document.getElementById('btn-capture');
const captureStatus = document.getElementById('capture-status');
const pulseCount = document.getElementById('pulse-count');
const captureDuration = document.getElementById('capture-duration');
const statusBadge = document.getElementById('status-badge');

const saveSection = document.getElementById('save-section');
const capturedPulsesSpan = document.getElementById('captured-pulses');
const signalNameInput = document.getElementById('signal-name');
const btnSave = document.getElementById('btn-save');
const btnDiscard = document.getElementById('btn-discard');

const signalsList = document.getElementById('signals-list');

// Initialize
document.addEventListener('DOMContentLoaded', () => {
    loadSignals();
    loadStatus();

    // Event listeners
    btnCapture.addEventListener('click', toggleCapture);
    btnSave.addEventListener('click', saveSignal);
    btnDiscard.addEventListener('click', discardSignal);
});

// API calls
async function api(endpoint, options = {}) {
    try {
        const url = endpoint.startsWith('http') ? endpoint : `${apiBase}${endpoint}`;
        const response = await fetch(url, {
            ...options,
            headers: {
                'Content-Type': 'application/json',
                ...options.headers
            }
        });

        if (!response.ok) {
            let payload = {};
            try {
                payload = await response.json();
            } catch (_) {
            }
            throw new Error(payload.error || `HTTP ${response.status}`);
        }

        return await response.json();
    } catch (error) {
        console.error('API error:', error);
        showToast('Connection error', 'error');
        throw error;
    }
}

// Capture functions
async function toggleCapture() {
    if (isCapturing) {
        await stopCapture();
    } else {
        await startCapture();
    }
}

async function startCapture() {
    try {
        const result = await api('/api/capture/start', { method: 'POST' });
        if (result.success) {
            isCapturing = true;
            updateCaptureUI();
            startPolling();
            showToast('Capturing... Press remote now');
        } else {
            showToast(result.error || 'Failed to start capture', 'error');
        }
    } catch (error) {
        console.error('Start capture error:', error);
    }
}

async function stopCapture() {
    try {
        stopPolling();
        const result = await api('/api/capture/stop', { method: 'POST' });
        isCapturing = false;
        updateCaptureUI();

        if (result.pulseCount > 0) {
            capturedPulses = result.pulseCount;
            showSaveDialog();
        } else {
            showToast('No signal captured', 'error');
        }
    } catch (error) {
        isCapturing = false;
        updateCaptureUI();
    }
}

function startPolling() {
    captureInterval = setInterval(async () => {
        try {
            const status = await api('/api/capture/status');
            pulseCount.textContent = status.pulseCount;
            captureDuration.textContent = Math.floor(status.duration / 1000) + 's';

            if (status.complete) {
                await stopCapture();
            }
        } catch (error) {
            // Ignore polling errors
        }
    }, 200);
}

function stopPolling() {
    if (captureInterval) {
        clearInterval(captureInterval);
        captureInterval = null;
    }
}

function updateCaptureUI() {
    if (isCapturing) {
        btnCapture.textContent = 'Stop Capture';
        btnCapture.classList.remove('btn-primary');
        btnCapture.classList.add('btn-danger');
        captureStatus.classList.remove('hidden');
        statusBadge.textContent = 'Capturing';
        statusBadge.classList.add('capturing');
    } else {
        btnCapture.textContent = 'Start Capture';
        btnCapture.classList.remove('btn-danger');
        btnCapture.classList.add('btn-primary');
        captureStatus.classList.add('hidden');
        statusBadge.textContent = 'Ready';
        statusBadge.classList.remove('capturing');
        pulseCount.textContent = '0';
        captureDuration.textContent = '0s';
    }
}

// Save dialog
function showSaveDialog() {
    capturedPulsesSpan.textContent = capturedPulses;
    signalNameInput.value = '';
    saveSection.classList.remove('hidden');
    signalNameInput.focus();
}

function hideSaveDialog() {
    saveSection.classList.add('hidden');
}

async function saveSignal() {
    const name = signalNameInput.value.trim() || 'Untitled';

    try {
        const result = await api(`/api/capture/save?name=${encodeURIComponent(name)}`, {
            method: 'POST'
        });

        if (result.success) {
            showToast('Signal saved!', 'success');
            hideSaveDialog();
            loadSignals();
        } else {
            showToast(result.error || 'Failed to save', 'error');
        }
    } catch (error) {
        console.error('Save error:', error);
    }
}

function discardSignal() {
    hideSaveDialog();
    showToast('Signal discarded');
}

// Signals list
async function loadSignals() {
    try {
        const result = await api('/api/signals');
        renderSignals(result.signals || []);
    } catch (error) {
        signalsList.innerHTML = '<p class="empty-message">Failed to load signals</p>';
    }
}

function renderSignals(signals) {
    if (signals.length === 0) {
        signalsList.innerHTML = '<p class="empty-message">No signals stored yet</p>';
        return;
    }

    signalsList.innerHTML = signals.map(signal => `
        <div class="signal-card" data-id="${signal.id}">
            <div class="signal-info">
                <h3>${escapeHtml(signal.name)}</h3>
                <div class="signal-meta">${signal.pulseCount} pulses | ${signal.frequency} MHz</div>
            </div>
            <div class="signal-actions">
                <button class="btn btn-primary btn-small" onclick="replaySignal('${signal.id}')">
                    Replay
                </button>
                <button class="btn btn-danger btn-small" onclick="deleteSignal('${signal.id}')">
                    Delete
                </button>
            </div>
        </div>
    `).join('');
}

async function replaySignal(id) {
    try {
        showToast('Replaying...');
        const result = await api(`/api/replay/${id}`, { method: 'POST' });

        if (result.success) {
            showToast('Signal transmitted!', 'success');
        } else {
            showToast(result.error || 'Replay failed', 'error');
        }
    } catch (error) {
        showToast('Replay failed', 'error');
    }
}

async function deleteSignal(id) {
    if (!confirm('Delete this signal?')) return;

    try {
        const result = await api(`/api/signals/${id}`, { method: 'DELETE' });

        if (result.success) {
            showToast('Signal deleted', 'success');
            loadSignals();
        } else {
            showToast(result.error || 'Delete failed', 'error');
        }
    } catch (error) {
        showToast('Delete failed', 'error');
    }
}

// System status
async function loadStatus() {
    try {
        const status = await api('/api/status');

        document.getElementById('info-frequency').textContent =
            status.frequency + ' MHz';
        document.getElementById('info-signals').textContent =
            status.signalCount;
        document.getElementById('info-storage').textContent =
            formatBytes(status.storageUsed) + ' / ' + formatBytes(status.storageTotal);
    } catch (error) {
        console.error('Status load error:', error);
    }
}

// Utilities
function escapeHtml(text) {
    const div = document.createElement('div');
    div.textContent = text;
    return div.innerHTML;
}

function formatBytes(bytes) {
    if (bytes < 1024) return bytes + ' B';
    if (bytes < 1024 * 1024) return (bytes / 1024).toFixed(1) + ' KB';
    return (bytes / (1024 * 1024)).toFixed(1) + ' MB';
}

function showToast(message, type = '') {
    // Remove existing toast
    const existing = document.querySelector('.toast');
    if (existing) existing.remove();

    const toast = document.createElement('div');
    toast.className = `toast ${type}`;
    toast.textContent = message;
    document.body.appendChild(toast);

    setTimeout(() => toast.remove(), 3000);
}

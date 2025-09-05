/*
 * BSD 3-Clause License
 *
 * Copyright (c) 2019-2025, Nordic Semiconductor ASA | nordicsemi.no
 * All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions are met:
 *
 * 1. Redistributions of source code must retain the above copyright notice, this
 *    list of conditions and the following disclaimer.
 *
 * 2. Redistributions in binary form must reproduce the above copyright notice,
 *    this list of conditions and the following disclaimer in the documentation
 *    and/or other materials provided with the distribution.
 *
 * 3. Neither the name of the copyright holder nor the names of its
 *    contributors may be used to endorse or promote products derived from
 *    this software without specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
 * AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 * IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
 * DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE
 * FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL
 * DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR
 * SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER
 * CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY,
 * OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 * OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

/**
 * Bluetooth LE Throughput Monitor
 * Connects to BLE devices advertising data 0x5900 and measures throughput
 * via NUS (Nordic UART Service) characteristic notifications
 */

class BluetoothThroughputMonitor {
    constructor() {
        // Application version
        this.version = '0.8';
        
        // Nordic UART Service (NUS) UUIDs
        this.NUS_SERVICE_UUID = '6e400001-b5a3-f393-e0a9-e50e24dcca9e';
        this.NUS_CHARACTERISTIC_TX_UUID = '6e400002-b5a3-f393-e0a9-e50e24dcca9e'; // Client TX -> Server RX - Write
        this.NUS_CHARACTERISTIC_RX_UUID = '6e400003-b5a3-f393-e0a9-e50e24dcca9e'; // Client RX -> Server TX - Notify

        // Connection Parameters GATT Service UUIDs
        this.CONNECTION_PARAMS_SERVICE_UUID = '57a70000-9350-11ed-a1eb-0242ac120002';
        this.STATUS_CHARACTERISTIC_UUID = '57a70001-9350-11ed-a1eb-0242ac120002';

        // Connection state
        this.device = null;
        this.server = null;
        this.service = null;
        this.rxCharacteristic = null;
        this.txCharacteristic = null;
        this.isConnected = false;

        // Connection parameters services and characteristics
        this.connectionParamServices = []; // Array to hold the 4 service instances
        this.connectionParametersTimer = null;

        // Throughput measurement
        this.startTime = null;
        this.totalBytes = 0;
        this.totalPackets = 0;
        this.throughputInterval = null;
        
        // Sliding window for real-time throughput (last 2 seconds of packets for averaging)
        this.packetHistory = [];

        // Smoothing for throughput display and graph
        this.smoothedThroughput = 0;
        this.smoothedPacketsPerSec = 0;
        this.smoothingFactor = 0.7; // 0.3 = gentle smoothing, 1.0 = no smoothing

        // Performance optimization - batch UI updates
        this.pendingUIUpdates = false;
        this.uiUpdateQueue = [];

        // Graph properties
        this.canvas = null;
        this.ctx = null;
        this.graphData = [];
        this.maxDataPoints = 60; // 60 seconds of data
        this.graphPaused = false;
        this.maxThroughput = 20; // Start with 20 kbps max scale for low throughput
        this.graphAnimationId = null;


        // Connection details from first packet
        this.connectionDetails = {
            parsed: false,
            l2capMtuTx: null,
            l2capMtuRx: null,
            phyTx: null,
            phyRx: null,
            interval: null,
            latency: null,
            timeout: null,
            dataLenTxLen: null,
            dataLenTxTime: null,
            dataLenRxLen: null,
            dataLenRxTime: null
        };

        // UI elements
        this.initializeUIElements();
        this.setupEventListeners();
        
        // Check Bluetooth support
        this.checkBluetoothSupport();
    }

    initializeUIElements() {
        this.elements = {
            connectBtn: document.getElementById('connectBtn'),
            disconnectBtn: document.getElementById('disconnectBtn'),
            connectionStatus: document.getElementById('connectionStatus'),
            deviceInfo: document.getElementById('deviceInfo'),
            throughputValue: document.getElementById('throughputValue'),
            packetsPerSec: document.getElementById('packetsPerSec'),
            totalBytes: document.getElementById('totalBytes'),
            totalPackets: document.getElementById('totalPackets'),
            duration: document.getElementById('duration'),
            dataDisplay: document.getElementById('dataDisplay'),
            formatToggle: document.getElementById('formatToggle'),
            clearData: document.getElementById('clearData'),
            eventLog: document.getElementById('eventLog'),
            errorModal: document.getElementById('errorModal'),
            errorMessage: document.getElementById('errorMessage'),
            closeModal: document.querySelector('.close'),
            throughputCanvas: document.getElementById('throughputCanvas'),
            pauseGraph: document.getElementById('pauseGraph'),
            clearGraph: document.getElementById('clearGraph'),
            darkModeToggle: document.getElementById('darkModeToggle'),
            throughputUnit: document.getElementById('throughputUnit'),
            graphLegendUnit: document.getElementById('graphLegendUnit')
        };
        
        // Initialize canvas
        this.initializeGraph();
        
        // Initialize dark mode
        this.initializeDarkMode();
    }

    setupEventListeners() {
        this.elements.connectBtn.addEventListener('click', () => this.connect());
        this.elements.disconnectBtn.addEventListener('click', () => this.disconnect());
        this.elements.clearData.addEventListener('click', () => this.clearDataDisplay());
        this.elements.closeModal.addEventListener('click', () => this.hideError());
        this.elements.formatToggle.addEventListener('change', () => this.updateDataDisplay());
        this.elements.pauseGraph.addEventListener('click', () => this.toggleGraphPause());
        this.elements.clearGraph.addEventListener('click', () => this.clearGraph());
        this.elements.darkModeToggle.addEventListener('change', () => this.toggleDarkMode());
        
        // Lesson link handler
        const lessonLink = document.getElementById('lessonLink');
        if (lessonLink) {
            lessonLink.addEventListener('click', (e) => {
                e.preventDefault();
                // Replace with your actual lesson URL
                window.open('https://academy.nordicsemi.com/courses/nrf54l-crash-course/lessons/lesson-5/', '_blank');
            });
        }
        
        // Close modal when clicking outside
        window.addEventListener('click', (event) => {
            if (event.target === this.elements.errorModal) {
                this.hideError();
            }
        });
    }

    checkBluetoothSupport() {
        if (!navigator.bluetooth) {
            this.showError('Bluetooth Web API is not supported in this browser. Please use Chrome, Edge, or another compatible browser with HTTPS.');
            this.elements.connectBtn.disabled = true;
        } else {
            this.log(`Bluetooth LE Throughput Monitor v${this.version} - Bluetooth Web API supported`, 'success');
        }
    }

    async connect() {
        try {
            this.updateConnectionStatus('connecting');
            this.log('Requesting Bluetooth device...', 'info');

            // Request device with specific advertising data filter
            const options = {
                filters: [
                    {
                        manufacturerData: [{
                            companyIdentifier: 0x5900 // Looking for advertising data 0x5900
                        }]
                    }
                ],
                optionalServices: [
                    this.NUS_SERVICE_UUID,
                    this.CONNECTION_PARAMS_SERVICE_UUID
                ]
            };

            this.device = await navigator.bluetooth.requestDevice(options);
            this.log(`Device selected: ${this.device.name || 'Unknown'}`, 'info');

            // Set up disconnect handler
            this.device.addEventListener('gattserverdisconnected', () => {
                this.onDisconnected();
            });

            // Connect to GATT server
            this.log('Connecting to GATT server...', 'info');
            this.server = await this.device.gatt.connect();

            // Get Nordic UART Service
            this.log('Getting NUS service...', 'info');
            this.service = await this.server.getPrimaryService(this.NUS_SERVICE_UUID);

            // Get characteristics
            this.log('Getting NUS characteristics...', 'info');
            this.rxCharacteristic = await this.service.getCharacteristic(this.NUS_CHARACTERISTIC_RX_UUID);
            this.txCharacteristic = await this.service.getCharacteristic(this.NUS_CHARACTERISTIC_TX_UUID); // Retrieved for completeness, not used in this demo

            // Start notifications
            this.log('Starting notifications...', 'info');
            await this.rxCharacteristic.startNotifications();
            this.rxCharacteristic.addEventListener('characteristicvaluechanged', (event) => {
                this.handleNotification(event);
            });

            // Update UI
            this.isConnected = true;
            this.updateConnectionStatus('connected');
            this.updateDeviceInfo();
            this.startThroughputMeasurement();

            // Set up timer to read connection parameters after 6 seconds
            this.connectionParametersTimer = setTimeout(() => {
                this.readConnectionParameters();
            }, 7000);

            this.log('Successfully connected and subscribed to notifications', 'success');

        } catch (error) {
            this.log(`Connection failed: ${error.message}`, 'error');
            this.showError(`Failed to connect: ${error.message}`);
            this.updateConnectionStatus('disconnected');
        }
    }

    async disconnect() {
        try {
            if (this.device && this.device.gatt.connected) {
                await this.device.gatt.disconnect();
            }
            this.onDisconnected();
            this.log('Disconnected successfully', 'info');
        } catch (error) {
            this.log(`Disconnect error: ${error.message}`, 'error');
            this.onDisconnected(); // Clean up anyway
        }
    }

    onDisconnected() {
        this.isConnected = false;
        this.device = null;
        this.server = null;
        this.service = null;
        this.rxCharacteristic = null;
        this.txCharacteristic = null;
        
        // Clear connection parameters services and timer
        this.connectionParamServices = [];
        if (this.connectionParametersTimer) {
            clearTimeout(this.connectionParametersTimer);
            this.connectionParametersTimer = null;
        }
        
        // Clear UI update queue and reset pending updates
        this.uiUpdateQueue = [];
        this.pendingUIUpdates = false;
        
        this.stopThroughputMeasurement();
        this.stopGraphAnimation();
        
        // Reset throughput display to 0
        this.elements.throughputValue.textContent = '0';
        this.elements.packetsPerSec.textContent = '0';
        this.elements.totalBytes.textContent = '0';
        this.elements.totalPackets.textContent = '0';
        this.elements.duration.textContent = '0s';
        
        this.updateConnectionStatus('disconnected');
        this.updateDeviceInfo(); // Clear device info
        this.clearConnectionDetails(); // Clear connection details on disconnect
        this.log('Device disconnected', 'warning');
    }

    handleNotification(event) {
        // Minimize processing in the critical path - get timestamp immediately
        const timestamp = Date.now();
        const byteLength = event.target.value.byteLength;
        
        // Fast path: Just update counters and store minimal data
        this.totalBytes += byteLength;
        this.totalPackets++;

        // Store in sliding window with minimal object creation
        this.packetHistory.push({
            bytes: byteLength,
            timestamp: timestamp
        });

        // Defer expensive operations (UI updates, data conversion)
        this.scheduleUIUpdate(event.target.value, timestamp);
    }

    scheduleUIUpdate(dataView, timestamp) {
        // Add to queue for batch processing
        this.uiUpdateQueue.push({
            dataView: dataView,
            timestamp: timestamp,
            packetNumber: this.totalPackets
        });

        // Use requestAnimationFrame for smooth UI updates (non-blocking)
        if (!this.pendingUIUpdates) {
            this.pendingUIUpdates = true;
            requestAnimationFrame(() => {
                this.processPendingUIUpdates();
            });
        }
    }

    processPendingUIUpdates() {
        // Check if we're still connected before processing UI updates
        if (!this.isConnected) {
            // Clear the queue and stop processing if disconnected
            this.uiUpdateQueue = [];
            this.pendingUIUpdates = false;
            return;
        }

        // Process queued UI updates in batches
        const batchSize = 5; // Process max 5 packets per frame
        const toProcess = this.uiUpdateQueue.splice(0, batchSize);
        
        toProcess.forEach(item => {
            const byteArray = new Uint8Array(item.dataView.buffer);
            this.displayReceivedData(byteArray, item.timestamp, item.packetNumber);
        });

        // Update stats once per batch
        if (toProcess.length > 0) {
            this.updateStatsDisplay();
        }

        // Continue processing if more items in queue and still connected
        if (this.uiUpdateQueue.length > 0 && this.isConnected) {
            requestAnimationFrame(() => {
                this.processPendingUIUpdates();
            });
        } else {
            this.pendingUIUpdates = false;
        }
    }

    displayReceivedData(byteArray, timestamp, packetNumber) {
        // Use cached timestamp if provided, otherwise create new one
        const timeString = timestamp ? new Date(timestamp).toLocaleTimeString() : new Date().toLocaleTimeString();
        const isHexFormat = this.elements.formatToggle.checked;
        
        let dataStr;
        if (isHexFormat) {
            // Optimized hex conversion
            dataStr = Array.from(byteArray, byte => 
                byte.toString(16).padStart(2, '0').toUpperCase()
            ).join(' ');
        } else {
            // Optimized ASCII conversion
            dataStr = Array.from(byteArray, byte => 
                (byte >= 32 && byte <= 126) ? 
                String.fromCharCode(byte) : 
                `[${byte.toString(16).padStart(2, '0').toUpperCase()}]`
            ).join('');
        }

        const formatLabel = isHexFormat ? 'HEX' : 'ASCII';
        
        // Use template literals for faster string creation
        const packetElement = document.createElement('div');
        packetElement.className = 'data-packet';
        packetElement.innerHTML = `<div class="packet-header">Packet ${packetNumber || this.totalPackets} [${timeString}] - ${byteArray.length} bytes (${formatLabel})</div><div class="packet-data">${dataStr}</div>`;

        this.elements.dataDisplay.appendChild(packetElement);
        
        // Batch DOM operations
        const displayElement = this.elements.dataDisplay;
        
        // Limit displayed packets more efficiently
        const children = displayElement.children;
        if (children.length > 100) {
            // Remove multiple elements at once for better performance
            const toRemove = children.length - 100;
            for (let i = 0; i < toRemove; i++) {
                displayElement.removeChild(children[0]);
            }
        }
        
        // Auto-scroll (expensive operation, do it less frequently)
        if (this.totalPackets % 5 === 0) { // Only scroll every 5th packet
            displayElement.scrollTop = displayElement.scrollHeight;
        }
    }

    updateDataDisplay() {
        // Clear and regenerate display when format changes
        // Note: This is a simplified approach. In a production app, 
        // you might want to store the raw data and regenerate the display
        this.clearDataDisplay();
    }

    clearDataDisplay() {
        this.elements.dataDisplay.innerHTML = '';
    }

    /**
     * Convert throughput from KB/s to appropriate units with detailed calculations
     * @param {number} kbps - Throughput in KB/s (kilobytes per second)
     * @returns {Object} - Object containing value, unit, and calculation details
     */
    convertThroughputUnits(kbps) {
        // Detailed calculation breakdown:
        // 1 KB/s = 1024 bytes/s
        // 1 kbps = 1000 bits/s = 125 bytes/s = 0.1220703125 KB/s
        // 1 Mbps = 1000 kbps = 1,000,000 bits/s
        
        const calculations = {
            originalKBps: kbps,
            bytesPerSecond: kbps * 1024, // Convert KB/s to bytes/s
        };

        // First convert KB/s to kbps for threshold comparison
        const kbpsValue = (kbps * 1024 * 8) / 1000;

        if (kbpsValue < 1000) {
            // Use kbps for throughput < 1000 kbps (< 1 Mbps)
            // Convert KB/s to kbps: KB/s * 1024 bytes/KB * 8 bits/byte / 1000 bits/kbps
            calculations.conversion = `${kbps} KB/s * 1024 bytes/KB * 8 bits/byte / 1000 bits/kbps = ${kbpsValue.toFixed(2)} kbps`;
            return {
                value: Math.round(kbpsValue * 100) / 100, // Round to 2 decimal places
                unit: 'kbps',
                calculations: calculations
            };
        } else {
            // Use Mbps for high throughput (≥ 1000 kbps = 1 Mbps)
            // Convert kbps to Mbps: kbps / 1000 kbps/Mbps
            const mbpsValue = kbpsValue / 1000;
            calculations.conversion = `${kbps} KB/s → ${kbpsValue.toFixed(2)} kbps / 1000 kbps/Mbps = ${mbpsValue.toFixed(3)} Mbps`;
            return {
                value: Math.round(mbpsValue * 100) / 100, // Round to 2 decimal places
                unit: 'Mbps',
                calculations: calculations
            };
        }
    }

    /**
     * Convert KB/s to kbps for graph display (always use kbps for graph consistency)
     * @param {number} kbps - Throughput in KB/s
     * @returns {number} - Throughput in kbps
     */
    convertToKbpsForGraph(kbps) {
        // Convert KB/s to kbps: KB/s * 1024 bytes/KB * 8 bits/byte / 1000 bits/kbps
        return (kbps * 1024 * 8) / 1000;
    }

    initializeGraph() {
        this.canvas = this.elements.throughputCanvas;
        if (!this.canvas) return; // Guard against missing canvas element
        
        this.ctx = this.canvas.getContext('2d');
        
        // Set canvas size for high DPI displays
        const rect = this.canvas.getBoundingClientRect();
        const dpr = window.devicePixelRatio || 1;
        this.canvas.width = rect.width * dpr;
        this.canvas.height = rect.height * dpr;
        this.ctx.scale(dpr, dpr);
        
        // Set canvas style size
        this.canvas.style.width = rect.width + 'px';
        this.canvas.style.height = rect.height + 'px';
        
        // Initialize empty graph
        this.drawGraph();
        
        // Initialize graph legend to show kbps
        if (this.elements.graphLegendUnit) {
            this.elements.graphLegendUnit.textContent = 'Throughput (kbps)';
        }
        
        // Start graph animation loop
        this.startGraphAnimation();
    }

    startGraphAnimation() {
        // Stop any existing animation first
        this.stopGraphAnimation();
        
        const animate = () => {
            if (!this.graphPaused && this.isConnected && this.ctx) {
                this.drawGraph();
            }
            this.graphAnimationId = requestAnimationFrame(animate);
        };
        animate();
    }

    stopGraphAnimation() {
        if (this.graphAnimationId) {
            cancelAnimationFrame(this.graphAnimationId);
            this.graphAnimationId = null;
        }
    }

    drawGraph() {
        if (!this.canvas || !this.ctx) return;
        
        const canvas = this.canvas;
        const ctx = this.ctx;
        const rect = canvas.getBoundingClientRect();
        const width = rect.width;
        const height = rect.height;
        
        // Clear canvas
        ctx.clearRect(0, 0, width, height);
        
        // Draw grid
        this.drawGrid(ctx, width, height);
        
        // Draw data line
        this.drawDataLine(ctx, width, height);
        
        // Update Y-axis labels
        this.updateYAxisLabels();
    }

    getCSSVariable(name) {
        return getComputedStyle(document.documentElement).getPropertyValue(name).trim();
    }

    drawGrid(ctx, width, height) {
        const padding = 40;
        const graphWidth = width - padding * 2;
        const graphHeight = height - padding * 2;
        
        // Use CSS variable for grid color
        ctx.strokeStyle = this.getCSSVariable('--border-color');
        ctx.lineWidth = 1;
        
        // Horizontal grid lines (5 lines)
        for (let i = 0; i <= 4; i++) {
            const y = padding + (graphHeight / 4) * i;
            ctx.beginPath();
            ctx.moveTo(padding, y);
            ctx.lineTo(width - padding, y);
            ctx.stroke();
        }
        
        // Vertical grid lines (6 lines for 60 seconds, every 10 seconds)
        for (let i = 0; i <= 6; i++) {
            const x = padding + (graphWidth / 6) * i;
            ctx.beginPath();
            ctx.moveTo(x, padding);
            ctx.lineTo(x, height - padding);
            ctx.stroke();
        }
    }

    drawDataLine(ctx, width, height) {
        if (this.graphData.length < 1) return;
        
        const padding = 40;
        const graphWidth = width - padding * 2;
        const graphHeight = height - padding * 2;
        
        // Get primary color from CSS variables
        const primaryColor = this.getCSSVariable('--primary-color');
        
        // Draw throughput line with gradient
        const gradient = ctx.createLinearGradient(0, padding, 0, height - padding);
        gradient.addColorStop(0, primaryColor + 'CC'); // 80% opacity
        gradient.addColorStop(1, primaryColor + '4D'); // 30% opacity
        
        // Fill area under the curve
        ctx.fillStyle = gradient;
        ctx.beginPath();
        
        let hasStarted = false;
        let firstX = 0;
        
        this.graphData.forEach((point, index) => {
            // Calculate X position based on actual position in the 60-point window
            const xPosition = this.maxDataPoints - this.graphData.length + index;
            const x = padding + (graphWidth / (this.maxDataPoints - 1)) * xPosition;
            const y = height - padding - (point.throughput / this.maxThroughput) * graphHeight;
            
            if (!hasStarted) {
                ctx.moveTo(x, height - padding);
                ctx.lineTo(x, y);
                firstX = x;
                hasStarted = true;
            } else {
                ctx.lineTo(x, y);
            }
        });
        
        if (hasStarted) {
            // Close the area
            const lastX = padding + (graphWidth / (this.maxDataPoints - 1)) * (this.maxDataPoints - 1);
            ctx.lineTo(lastX, height - padding);
            ctx.lineTo(firstX, height - padding);
            ctx.fill();
            
            // Draw the line on top
            ctx.strokeStyle = primaryColor;
            ctx.lineWidth = 2;
            ctx.beginPath();
            
            this.graphData.forEach((point, index) => {
                const xPosition = this.maxDataPoints - this.graphData.length + index;
                const x = padding + (graphWidth / (this.maxDataPoints - 1)) * xPosition;
                const y = height - padding - (point.throughput / this.maxThroughput) * graphHeight;
                
                if (index === 0) {
                    ctx.moveTo(x, y);
                } else {
                    ctx.lineTo(x, y);
                }
            });
            ctx.stroke();
            
            // Draw data points
            ctx.fillStyle = primaryColor;
            this.graphData.forEach((point, index) => {
                const xPosition = this.maxDataPoints - this.graphData.length + index;
                const x = padding + (graphWidth / (this.maxDataPoints - 1)) * xPosition;
                const y = height - padding - (point.throughput / this.maxThroughput) * graphHeight;
                
                ctx.beginPath();
                ctx.arc(x, y, 3, 0, 2 * Math.PI);
                ctx.fill();
            });
        }
    }

    updateYAxisLabels() {
        const labels = document.querySelectorAll('.y-label');
        labels.forEach((label, index) => {
            const value = this.maxThroughput - (this.maxThroughput / 4) * index;
            label.textContent = Math.round(value * 10) / 10; // Round to 1 decimal place
        });
    }

    addGraphDataPoint(throughput) {
        if (this.graphPaused) return;
        
        // Add new data point
        this.graphData.push({
            throughput: throughput,
            timestamp: Date.now()
        });
        
        // Remove old data points
        if (this.graphData.length > this.maxDataPoints) {
            this.graphData.shift();
        }
        
        // Auto-scaling optimized for low throughput ranges (0.4 kbps - 1.2 Mbps)
        const currentMaxThroughput = Math.max(...this.graphData.map(p => p.throughput));
        
        // Define scaling tiers for better resolution at low throughput
        if (this.graphData.length >= 10) { // Only after we have some data
            const recentMax = Math.max(...this.graphData.slice(-10).map(p => p.throughput));
            
            if (recentMax <= 5) {
                // Very low throughput: 0.4 - 5 kbps range
                this.maxThroughput = Math.max(recentMax * 2, 10); // Scale to 10 kbps minimum
            } else if (recentMax <= 50) {
                // Low throughput: 5 - 50 kbps range  
                this.maxThroughput = Math.max(recentMax * 1.5, 50);
            } else if (recentMax <= 200) {
                // Medium-low throughput: 50 - 200 kbps range
                this.maxThroughput = Math.max(recentMax * 1.3, 250);
            } else if (recentMax <= 1000) {
                // Medium throughput: 200 - 1000 kbps range
                this.maxThroughput = Math.max(recentMax * 1.2, 1200);
            } else {
                // High throughput: > 1000 kbps range
                this.maxThroughput = Math.max(recentMax * 1.2, 1400);
            }
        } else {
            // Initial default scale for very low throughput expected
            this.maxThroughput = 20; // Start with 20 kbps scale instead of 1400
        }
    }

    toggleGraphPause() {
        this.graphPaused = !this.graphPaused;
        const btn = this.elements.pauseGraph;
        
        if (this.graphPaused) {
            btn.innerHTML = '▶️ Resume';
            btn.classList.add('btn-primary');
            btn.classList.remove('btn-small');
        } else {
            btn.innerHTML = '⏸️ Pause';
            btn.classList.remove('btn-primary');
            btn.classList.add('btn-small');
        }
    }

    clearGraph() {
        this.graphData = [];
        this.maxThroughput = 20; // Reset to 20 kbps for low throughput
        if (this.ctx) {
            this.drawGraph();
        }
        this.log('Graph data cleared', 'info');
    }

    startThroughputMeasurement() {
        this.startTime = Date.now();
        this.totalBytes = 0;
        this.totalPackets = 0;
        this.packetHistory = [];
        
        // Reset smoothing values
        this.smoothedThroughput = 0;
        this.smoothedPacketsPerSec = 0;
        
        // Clear any pending UI updates from previous connections
        this.uiUpdateQueue = [];
        this.pendingUIUpdates = false;
        
        // Reset graph
        this.graphData = [];
        this.maxThroughput = 20; // Reset to 20 kbps for low throughput
        this.graphPaused = false;
        if (this.elements.pauseGraph) {
            this.elements.pauseGraph.innerHTML = '⏸️ Pause';
            this.elements.pauseGraph.classList.remove('btn-primary');
            this.elements.pauseGraph.classList.add('btn-small');
        }
        
        // Restart graph animation
        this.startGraphAnimation();

        // Update throughput display every second
        this.throughputInterval = setInterval(() => {
            this.updateThroughputDisplay();
        }, 1000);
    }

    stopThroughputMeasurement() {
        if (this.throughputInterval) {
            clearInterval(this.throughputInterval);
            this.throughputInterval = null;
        }
    }

    updateThroughputDisplay() {
        if (!this.startTime) return;

        let throughput = 0;
        let packetsPerSecond = 0;

        const currentTime = Date.now();
        const twoSecondsAgo = currentTime - 2000;

        // Filter packets received in the past 2 seconds
        const recentPackets = this.packetHistory.filter(packet => packet.timestamp >= twoSecondsAgo);

        if (recentPackets.length > 0) {
            // Calculate total bytes from packets in the past 2 seconds
            const totalBytesInPastTwoSeconds = recentPackets.reduce((sum, packet) => sum + packet.bytes, 0);
            
            // Calculate average: divide by 2 to get bytes per second
            const bytesPerSecond = totalBytesInPastTwoSeconds / 2;
            const kilobytesPerSecond = bytesPerSecond / 1024;
            
            // Calculate packets per second (average over 2 seconds)
            packetsPerSecond = recentPackets.length / 2;
            
            // Set raw throughput
            throughput = Math.round(kilobytesPerSecond * 100) / 100; // Round to 2 decimal places
        } else {
            // No packets in the past 2 seconds
            throughput = 0;
            packetsPerSecond = 0;
        }

        // Apply exponential smoothing for display values
        // smoothingFactor: 0.3 = gentle smoothing, 1.0 = no smoothing
        this.smoothedThroughput = this.smoothedThroughput + this.smoothingFactor * (throughput - this.smoothedThroughput);
        this.smoothedPacketsPerSec = this.smoothedPacketsPerSec + this.smoothingFactor * (packetsPerSecond - this.smoothedPacketsPerSec);

        // Clean up old packets (keep only last 10 seconds for memory efficiency)
        const tenSecondsAgo = currentTime - 10000;
        while (this.packetHistory.length > 0 && this.packetHistory[0].timestamp < tenSecondsAgo) {
            this.packetHistory.shift();
        }

        // Add animation class
        this.elements.throughputValue.classList.add('updating');
        this.elements.packetsPerSec.classList.add('updating');
        setTimeout(() => {
            this.elements.throughputValue.classList.remove('updating');
            this.elements.packetsPerSec.classList.remove('updating');
        }, 300);

        // Convert smoothed throughput to appropriate units for display
        const throughputData = this.convertThroughputUnits(this.smoothedThroughput);
        
        // Log calculation details for debugging (use raw values)
        if (throughput > 0) {
            console.log('Raw Throughput:', throughput, 'KB/s, Smoothed:', this.smoothedThroughput.toFixed(2), 'KB/s');
        }

        // Update throughput display with smoothed values
        // Show whole numbers for kbps, keep decimals for Mbps
        if (throughputData.value > 0) {
            if (throughputData.unit === 'kbps') {
                // Round to whole number for kbps
                this.elements.throughputValue.textContent = Math.round(throughputData.value).toString();
            } else {
                // Keep 2 decimal places for Mbps
                this.elements.throughputValue.textContent = throughputData.value.toFixed(2);
            }
        } else {
            this.elements.throughputValue.textContent = '0';
        }
        this.elements.packetsPerSec.textContent = Math.round(this.smoothedPacketsPerSec).toLocaleString();
        
        // Update the unit display
        if (this.elements.throughputUnit) {
            this.elements.throughputUnit.textContent = throughputData.unit;
        }
        
        this.updateStatsDisplay();
        
        // Add data point to graph using smoothed values for smoother graph
        // Convert smoothed throughput to kbps for graph consistency
        const kbpsForGraph = this.convertToKbpsForGraph(this.smoothedThroughput);
        this.addGraphDataPoint(kbpsForGraph);
    }

    updateStatsDisplay() {
        if (!this.startTime) return;

        const currentTime = Date.now();
        const elapsedSeconds = Math.round((currentTime - this.startTime) / 1000);

        this.elements.totalBytes.textContent = this.totalBytes.toLocaleString();
        this.elements.totalPackets.textContent = this.totalPackets.toLocaleString();
        this.elements.duration.textContent = `${elapsedSeconds}s`;
    }

    updateConnectionStatus(status) {
        this.elements.connectionStatus.className = `status-indicator ${status}`;
        
        switch (status) {
            case 'connected':
                this.elements.connectionStatus.textContent = 'Connected';
                this.elements.connectBtn.disabled = true;
                this.elements.disconnectBtn.disabled = false;
                break;
            case 'connecting':
                this.elements.connectionStatus.textContent = 'Connecting...';
                this.elements.connectBtn.disabled = true;
                this.elements.disconnectBtn.disabled = true;
                break;
            case 'disconnected':
            default:
                this.elements.connectionStatus.textContent = 'Disconnected';
                this.elements.connectBtn.disabled = false;
                this.elements.disconnectBtn.disabled = true;
                break;
        }
    }

    updateDeviceInfo() {
        // Device info display removed - keeping method for compatibility
        this.elements.deviceInfo.innerHTML = '';
    }

    log(message, level = 'info') {
        const timestamp = new Date().toLocaleTimeString();
        const logEntry = document.createElement('div');
        logEntry.className = 'log-entry';
        logEntry.innerHTML = `
            <span class="log-timestamp">[${timestamp}]</span>
            <span class="log-level-${level}">${message}</span>
        `;

        this.elements.eventLog.appendChild(logEntry);
        this.elements.eventLog.scrollTop = this.elements.eventLog.scrollHeight;

        // Limit log entries
        if (this.elements.eventLog.children.length > 50) {
            this.elements.eventLog.removeChild(this.elements.eventLog.firstChild);
        }

        // Also log to console
        console.log(`[BLE Monitor] ${message}`);
    }

    showError(message) {
        this.elements.errorMessage.textContent = message;
        this.elements.errorModal.style.display = 'block';
    }

    hideError() {
        this.elements.errorModal.style.display = 'none';
    }

    initializeDarkMode() {
        const darkModeToggle = this.elements.darkModeToggle;
        
        // Check if user has a saved preference
        const savedTheme = localStorage.getItem('theme');
        
        let shouldUseDarkMode = false;
        
        if (savedTheme !== null) {
            // Use saved preference if available (user has manually set a preference)
            shouldUseDarkMode = savedTheme === 'dark';
        } else {
            // Auto-detect system preference if no manual preference is saved
            shouldUseDarkMode = window.matchMedia && window.matchMedia('(prefers-color-scheme: dark)').matches;
        }
        
        // Apply the theme
        document.documentElement.setAttribute('data-theme', shouldUseDarkMode ? 'dark' : 'light');
        darkModeToggle.checked = shouldUseDarkMode;
        
        // Listen for system theme changes (only when user hasn't set a manual preference)
        if (window.matchMedia) {
            const mediaQuery = window.matchMedia('(prefers-color-scheme: dark)');
            mediaQuery.addEventListener('change', (e) => {
                // Only auto-update if user hasn't manually set a preference
                if (localStorage.getItem('theme') === null) {
                    const newTheme = e.matches ? 'dark' : 'light';
                    document.documentElement.setAttribute('data-theme', newTheme);
                    darkModeToggle.checked = e.matches;
                    
                    // Redraw the graph with new colors
                    if (this.canvas && this.ctx) {
                        this.drawGraph();
                    }
                }
            });
        }
    }

    toggleDarkMode() {
        const currentTheme = document.documentElement.getAttribute('data-theme');
        const newTheme = currentTheme === 'dark' ? 'light' : 'dark';
        
        document.documentElement.setAttribute('data-theme', newTheme);
        
        // Save user preference (this overrides auto-detection)
        localStorage.setItem('theme', newTheme);
        
        // Redraw the graph with new colors
        if (this.canvas && this.ctx) {
            this.drawGraph();
        }
    }

    parseConnectionDetails(dataView) {
        try {
            // Decode the data to string
            const decoder = new TextDecoder('utf-8');
            const message = decoder.decode(dataView);
            
            // Parse the connection parameters using regex
            const l2capRegex = /L2CAP MTU TX:(\d+) RX:(\d+)/;
            const phyRegex = /PHY TX:([^|]+) RX:([^|]+)/;
            const intervalRegex = /Interval:([\d.]+)ms/;
            const latencyRegex = /Latency:(\d+)/;
            const timeoutRegex = /Timeout:(\d+)ms/;
            const dataLenTxRegex = /DataLen TX:len:(\d+) time:(\d+)us/;
            const dataLenRxRegex = /RX:len:(\d+) time:(\d+)us/;

            // Extract L2CAP MTU
            const l2capMatch = message.match(l2capRegex);
            if (l2capMatch) {
                this.connectionDetails.l2capMtuTx = parseInt(l2capMatch[1]);
                this.connectionDetails.l2capMtuRx = parseInt(l2capMatch[2]);
            }

            // Extract PHY information
            const phyMatch = message.match(phyRegex);
            if (phyMatch) {
                const allowedPhyValues = ["LE 1M", "LE 2M", "LE Coded"];
                const phyTxValue = phyMatch[1].trim();
                const phyRxValue = phyMatch[2].trim();
                
                // Validate PHY TX value
                if (allowedPhyValues.includes(phyTxValue)) {
                    this.connectionDetails.phyTx = phyTxValue;
                } else {
                    this.connectionDetails.phyTx = 'N/A';
                    this.log(`Invalid PHY TX value detected: "${phyTxValue}" (allowed values: ${allowedPhyValues.join(', ')})`, 'warning');
                }
                
                // Validate PHY RX value
                if (allowedPhyValues.includes(phyRxValue)) {
                    this.connectionDetails.phyRx = phyRxValue;
                } else {
                    this.connectionDetails.phyRx = 'N/A';
                    this.log(`Invalid PHY RX value detected: "${phyRxValue}" (allowed values: ${allowedPhyValues.join(', ')})`, 'warning');
                }
            }

            // Extract interval
            const intervalMatch = message.match(intervalRegex);
            if (intervalMatch) {
                const intervalValue = parseFloat(intervalMatch[1]);
                // Validate interval range: 7.5ms to 4000ms (4 seconds)
                if (intervalValue >= 7.5 && intervalValue <= 4000) {
                    this.connectionDetails.interval = intervalValue;
                } else {
                    this.connectionDetails.interval = 'N/A';
                    this.log(`Invalid connection interval detected: ${intervalValue}ms (valid range: 7.5-4000ms)`, 'warning');
                }
            }

            // Extract latency
            const latencyMatch = message.match(latencyRegex);
            if (latencyMatch) {
                this.connectionDetails.latency = parseInt(latencyMatch[1]);
            }

            // Extract timeout
            const timeoutMatch = message.match(timeoutRegex);
            if (timeoutMatch) {
                this.connectionDetails.timeout = parseInt(timeoutMatch[1]);
            }

            // Extract DataLen TX
            const dataLenTxMatch = message.match(dataLenTxRegex);
            if (dataLenTxMatch) {
                this.connectionDetails.dataLenTxLen = parseInt(dataLenTxMatch[1]);
                this.connectionDetails.dataLenTxTime = parseInt(dataLenTxMatch[2]);
            }

            // Extract DataLen RX
            const dataLenRxMatch = message.match(dataLenRxRegex);
            if (dataLenRxMatch) {
                this.connectionDetails.dataLenRxLen = parseInt(dataLenRxMatch[1]);
                this.connectionDetails.dataLenRxTime = parseInt(dataLenRxMatch[2]);
            }

            this.connectionDetails.parsed = true;
            this.updateConnectionDetailsUI();
            
            this.log('Connection details parsed successfully', 'success');
        } catch (error) {
            this.log(`Error parsing connection details: ${error.message}`, 'error');
        }
    }

    async readConnectionParameters() {
        try {
            this.log('Reading connection parameters from NSMS service instances...', 'info');

            // Get all instances of the connection parameters service
            const services = await this.server.getPrimaryServices(this.CONNECTION_PARAMS_SERVICE_UUID);
            this.log(`Found ${services.length} NSMS service instances`, 'info');
            
            if (services.length < 4) {
                this.log(`Warning: Expected 4 service instances, found ${services.length}`, 'warning');
            }

            // Process each service instance and parse content dynamically
            for (let i = 0; i < services.length; i++) {
                try {
                    const service = services[i];
                    this.log(`Processing NSMS service instance ${i + 1}`, 'info');

                    // Read the specific status characteristic
                    const statusCharacteristic = await service.getCharacteristic(this.STATUS_CHARACTERISTIC_UUID);
                    const statusValue = await statusCharacteristic.readValue();
                    
                    // Log raw data
                    const uint8Array = new Uint8Array(statusValue.buffer);
                    const hexString = Array.from(uint8Array, byte => byte.toString(16).padStart(2, '0')).join(' ');
                    const asciiString = Array.from(uint8Array, byte => 
                        (byte >= 32 && byte <= 126) ? 
                        String.fromCharCode(byte) : 
                        `[${byte.toString(16).padStart(2, '0')}]`
                    ).join('');
                    this.log(`Instance ${i + 1} Status Characteristic: Raw bytes: [${hexString}], Length: ${statusValue.byteLength}`, 'info');
                    this.log(`Instance ${i + 1} ASCII: ${asciiString}`, 'info');
                    
                    // Parse content dynamically based on what's actually in the string
                    this.parseConnectionParameterInstance(asciiString, i + 1);

                } catch (error) {
                    this.log(`Error reading NSMS service instance ${i + 1}: ${error.message}`, 'warning');
                }
            }

            // Mark as parsed and update UI
            this.connectionDetails.parsed = true;
            this.updateConnectionDetailsUI();
            this.log('Connection parameters read successfully from NSMS service instances', 'success');

        } catch (error) {
            this.log(`Error reading connection parameters: ${error.message}`, 'error');
        }
    }

    parseConnectionParameterInstance(asciiString, instanceNumber) {
        // PHY information pattern: TX: 2M, RX: 2M (or 1M, CODED, etc.)
        const phyRegex = /TX:\s*(\w+),\s*RX:\s*(\w+)/;
        const phyMatch = asciiString.match(phyRegex);
        
        // L2CAP MTU pattern: TX: 527, RX: 498 (numeric values)
        const mtuRegex = /TX:\s*(\d+),\s*RX:\s*(\d+)/;
        const mtuMatch = asciiString.match(mtuRegex);
        
        // Data Length pattern: TX: len: 251 time: 2120us, RX: len: 251 time: 2120us
        const dataLenRegex = /TX:\s*len:\s*(\d+)\s*time:\s*(\d+)us,\s*RX:\s*len:\s*(\d+)\s*time:\s*(\d+)us/;
        const dataLenMatch = asciiString.match(dataLenRegex);
        
        // Connection parameters pattern: Interval: 12, Latency: 0, Timeout: 21
        const connParamsRegex = /Interval:\s*(\d+),\s*Latency:\s*(\d+),\s*Timeout:\s*(\d+)/;
        const connParamsMatch = asciiString.match(connParamsRegex);

        // Determine content type and parse accordingly
        if (dataLenMatch) {
            // Data Length Extension information
            this.connectionDetails.dataLenTxLen = parseInt(dataLenMatch[1]);
            this.connectionDetails.dataLenTxTime = parseInt(dataLenMatch[2]);
            this.connectionDetails.dataLenRxLen = parseInt(dataLenMatch[3]);
            this.connectionDetails.dataLenRxTime = parseInt(dataLenMatch[4]);
            this.log(`Instance ${instanceNumber} - Parsed Data Length TX: len:${this.connectionDetails.dataLenTxLen} time:${this.connectionDetails.dataLenTxTime}us, RX: len:${this.connectionDetails.dataLenRxLen} time:${this.connectionDetails.dataLenRxTime}us`, 'info');
        }
        else if (connParamsMatch) {
            // Connection parameters (Interval, Latency, Timeout)
            this.connectionDetails.interval = parseFloat(connParamsMatch[1]) * 1.25; // Convert to ms
            this.connectionDetails.latency = parseInt(connParamsMatch[2]);
            this.connectionDetails.timeout = parseInt(connParamsMatch[3]) * 10; // Convert to ms
            this.log(`Instance ${instanceNumber} - Parsed Connection Params - Interval: ${this.connectionDetails.interval}ms, Latency: ${this.connectionDetails.latency}, Timeout: ${this.connectionDetails.timeout}ms`, 'info');
        }
        else if (phyMatch && isNaN(phyMatch[1])) {
            // PHY information (non-numeric TX/RX values like 1M, 2M, CODED)
            this.connectionDetails.phyTx = `LE ${phyMatch[1]}`;
            this.connectionDetails.phyRx = `LE ${phyMatch[2]}`;
            this.log(`Instance ${instanceNumber} - Parsed PHY TX: ${this.connectionDetails.phyTx}, RX: ${this.connectionDetails.phyRx}`, 'info');
        }
        else if (mtuMatch) {
            // L2CAP MTU information (numeric TX/RX values)
            this.connectionDetails.l2capMtuTx = parseInt(mtuMatch[1]);
            this.connectionDetails.l2capMtuRx = parseInt(mtuMatch[2]);
            this.log(`Instance ${instanceNumber} - Parsed L2CAP MTU TX: ${this.connectionDetails.l2capMtuTx}, RX: ${this.connectionDetails.l2capMtuRx}`, 'info');
        }
        else {
            this.log(`Instance ${instanceNumber} - Could not parse data: ${asciiString}`, 'warning');
        }
    }

    updateConnectionDetailsUI() {
        if (!this.connectionDetails.parsed) return;

        // Show the connection details section
        const connectionDetailsSection = document.getElementById('connectionDetails');
        if (connectionDetailsSection) {
            connectionDetailsSection.style.display = 'block';
        }

        // Update L2CAP MTU
        const l2capElement = document.getElementById('l2capMtu');
        if (l2capElement && this.connectionDetails.l2capMtuTx !== null && this.connectionDetails.l2capMtuRx !== null) {
            l2capElement.textContent = `TX:${this.connectionDetails.l2capMtuTx} RX:${this.connectionDetails.l2capMtuRx}`;
        }

        // Update PHY information
        const phyElement = document.getElementById('phyInfo');
        if (phyElement && this.connectionDetails.phyTx && this.connectionDetails.phyRx) {
            phyElement.textContent = `TX:${this.connectionDetails.phyTx} RX:${this.connectionDetails.phyRx}`;
        }

        // Update interval information
        const intervalElement = document.getElementById('intervalInfo');
        if (intervalElement && this.connectionDetails.interval !== null) {
            if (this.connectionDetails.interval === 'N/A') {
                intervalElement.textContent = 'N/A';
            } else {
                intervalElement.textContent = `${this.connectionDetails.interval.toFixed(2)}ms`;
            }
        }

        // Update latency
        const latencyElement = document.getElementById('latencyInfo');
        if (latencyElement && this.connectionDetails.latency !== null) {
            latencyElement.textContent = `${this.connectionDetails.latency}`;
        }

        // Update timeout
        const timeoutElement = document.getElementById('timeoutInfo');
        if (timeoutElement && this.connectionDetails.timeout !== null) {
            timeoutElement.textContent = `${this.connectionDetails.timeout}ms`;
        }

        // Update DataLen TX
        const dataLenTxElement = document.getElementById('dataLenTx');
        if (dataLenTxElement && this.connectionDetails.dataLenTxLen !== null && this.connectionDetails.dataLenTxTime !== null) {
            dataLenTxElement.textContent = `len:${this.connectionDetails.dataLenTxLen} time:${this.connectionDetails.dataLenTxTime}us`;
        }

        // Update DataLen RX
        const dataLenRxElement = document.getElementById('dataLenRx');
        if (dataLenRxElement && this.connectionDetails.dataLenRxLen !== null && this.connectionDetails.dataLenRxTime !== null) {
            dataLenRxElement.textContent = `len:${this.connectionDetails.dataLenRxLen} time:${this.connectionDetails.dataLenRxTime}us`;
        }
    }

    clearConnectionDetails() {
        // Reset connection details object
        this.connectionDetails = {
            parsed: false,
            l2capMtuTx: null,
            l2capMtuRx: null,
            phyTx: null,
            phyRx: null,
            interval: null,
            latency: null,
            timeout: null,
            dataLenTxLen: null,
            dataLenTxTime: null,
            dataLenRxLen: null,
            dataLenRxTime: null
        };

        // Hide the connection details section
        const connectionDetailsSection = document.getElementById('connectionDetails');
        if (connectionDetailsSection) {
            connectionDetailsSection.style.display = 'none';
        }

        // Clear UI elements
        const elements = ['l2capMtu', 'phyInfo', 'intervalInfo', 'latencyInfo', 'timeoutInfo', 'dataLenTx', 'dataLenRx'];
        elements.forEach(id => {
            const element = document.getElementById(id);
            if (element) {
                element.textContent = '--';
            }
        });
    }
}

// Initialize the app when the page loads
document.addEventListener('DOMContentLoaded', () => {
    // Initialize the Bluetooth throughput monitor
    new BluetoothThroughputMonitor();
});

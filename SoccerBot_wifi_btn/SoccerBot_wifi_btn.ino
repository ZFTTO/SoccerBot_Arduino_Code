/*
ESP32 Web SoccerBot Controller (motor + 360servo)
WiFi + WebServer web remote UI with pointer-event touch buttons
Libraries: ESP32 Core, ESP32Servo
*/

#include <WiFi.h>
#include <WebServer.h>
#include <ESP32Servo.h>

// Motor and kicker pins (unchanged)
const int leftMotor1  = 0;
const int leftMotor2  = 1;
const int rightMotor1 = 2;
const int rightMotor2 = 3;
const int kickerPin   = 4;

int currentSpeed = 180;
const char *ssid = "LuluLab_button";
const char *password = "12345678";

WebServer server(80);
Servo kickerServo;

unsigned long lastMoveTime = 0;
const unsigned long TIMEOUT = 600; // ms; keep the fail-safe
bool isMoving = false;

// Embedded web page: this is what the ESP32 actually serves.
const char *htmlPage = R"rawliteral(
<!doctype html>
<html lang="en">
<head>
    <meta charset="UTF-8" />
    <meta name="viewport" content="width=device-width, initial-scale=1.0, maximum-scale=1.0, user-scalable=no" />
    <title>Soccer Bot C3</title>
    <style>
        /* Disable text selection, long-press selection menu, and blue tap highlights. */
        html, body, body * {
            -webkit-user-select: none !important;
            user-select: none !important;
            -webkit-touch-callout: none !important;
            -webkit-tap-highlight-color: transparent;
        }
        html, body { overscroll-behavior: none; }
        /* Don't disable pointer gestures for the speed slider. */
        .btn, .btn-kick { touch-action: none; cursor: pointer; }

        body {
            font-family: sans-serif;
            background: #f0f2f5;
            margin: 0;
            overflow: hidden;
            text-align: center;
        }
        .header {
            background: #1976d2;
            color: white;
            padding: 15px;
            font-weight: bold;
        }
        .container {
            display: flex;
            justify-content: space-around;
            align-items: center;
            height: 65vh;
        }
        .d-pad {
            display: grid;
            grid-template-columns: repeat(3, 75px);
            grid-gap: 10px;
        }
        .btn {
            width: 75px;
            height: 75px;
            border-radius: 15px;
            border: none;
            background: white;
            box-shadow: 0 4px #bbb;
            font-size: 18px;
            font-weight: bold;
        }
        .btn:active {
            box-shadow: 0 1px #bbb;
            transform: translateY(3px);
            background: #eee;
        }
        .btn-kick {
            width: 110px;
            height: 110px;
            border-radius: 50%;
            border: 4px solid white;
            background: #ff9800;
            color: white;
            font-size: 35px;
            box-shadow: 0 6px #e68a00;
        }
        .btn-kick:active {
            transform: translateY(5px);
            background: #ff9800;
            box-shadow: 0 1px #e68a00;
        }
        .speed-ctrl {
            padding: 20px;
            background: white;
            border-radius: 20px;
            margin: 10px 20px;
            font-weight: 800;
            font-size: 15px;
            color: #333;
        }
        input[type="range"] { width: 80%; }
    </style>
</head>
<body>
    <div class="header">⚽ ESP32-C3 SoccerBot</div>
    <div class="container">
        <div class="d-pad">
            <div></div>
            <button class="btn"
                    onpointerdown="startDrive(event, 'forward')"
                    onpointerup="stopDrive(event)"
                    onpointercancel="stopDrive(event)"
                    onpointerleave="stopDrive(event)">▲</button>
            <div></div>
            <button class="btn"
                    onpointerdown="startDrive(event, 'left')"
                    onpointerup="stopDrive(event)"
                    onpointercancel="stopDrive(event)"
                    onpointerleave="stopDrive(event)">◀</button>
            <button class="btn" style="background: #ffcdd2"
                    onclick="stopDrive()">■</button>
            <button class="btn"
                    onpointerdown="startDrive(event, 'right')"
                    onpointerup="stopDrive(event)"
                    onpointercancel="stopDrive(event)"
                    onpointerleave="stopDrive(event)">▶</button>
            <div></div>
            <button class="btn"
                    onpointerdown="startDrive(event, 'backward')"
                    onpointerup="stopDrive(event)"
                    onpointercancel="stopDrive(event)"
                    onpointerleave="stopDrive(event)">▼</button>
            <div></div>
        </div>
        <button class="btn-kick"
                onpointerdown="send('kick')"
                onpointerup="send('kicker_stop')"
                onpointerleave="send('kicker_stop')"
                onpointercancel="send('kicker_stop')">⚽</button>
    </div>
    <div class="speed-ctrl">
        Speed Control: <span id="speedVal">180</span><br />
        <input type="range" min="0" max="255" value="180"
               oninput="updateSpeed(this.value)" />
    </div>
    <script>
        let driveTimer = null;
        let driveCommand = null;
        let drivePointerId = null;

        function send(cmd) {
            fetch('/' + cmd, { cache: 'no-store' })
                .catch(err => console.error('SoccerBot request failed:', err));
        }

        function startDrive(event, cmd) {
            event.preventDefault();
            // Only one finger/button may own driving at a time.
            if (drivePointerId !== null) return;
            drivePointerId = event.pointerId;
            driveCommand = cmd;

            send(cmd); // Move immediately
            clearInterval(driveTimer);
            driveTimer = setInterval(() => {
                if (drivePointerId !== null && driveCommand !== null) {
                    send(driveCommand); // Refresh ESP32 watchdog while held
                }
            }, 200);
        }

        function stopDrive(event) {
            // Ignore releases from a different touch/pointer.
            if (event && event.pointerId !== drivePointerId) return;
            clearInterval(driveTimer);
            driveTimer = null;
            driveCommand = null;
            drivePointerId = null;
            send('stop');
        }

        function updateSpeed(val) {
            document.getElementById('speedVal').innerText = val;
            fetch('/setSpeed?val=' + encodeURIComponent(val), { cache: 'no-store' })
                .catch(err => console.error('Speed update failed:', err));
        }

        function safetyStop() {
            stopDrive();
            send('kicker_stop');
        }
        window.addEventListener('blur', safetyStop);
        window.addEventListener('pagehide', safetyStop);
        document.addEventListener('visibilitychange', () => {
            if (document.hidden) safetyStop();
        });
    </script>
</body>
</html>
)rawliteral";

// Motor movement
void move(int l1, int l2, int r1, int r2) {
    analogWrite(leftMotor1, l1);
    analogWrite(leftMotor2, l2);
    analogWrite(rightMotor1, r1);
    analogWrite(rightMotor2, r2);

    lastMoveTime = millis();
    isMoving = (l1 != 0 || l2 != 0 || r1 != 0 || r2 != 0);
}

void moveForward()  { move(currentSpeed, 0, currentSpeed, 0); }
void moveBackward() { move(0, currentSpeed, 0, currentSpeed); }
void turnLeft()     { move(0, currentSpeed, currentSpeed, 0); }
void turnRight()    { move(currentSpeed, 0, 0, currentSpeed); }
void stopMoving()   { move(0, 0, 0, 0); }

void kicking()  { kickerServo.write(180); }
void stopKick() { kickerServo.write(90); }

void setup() {
    Serial.begin(115200);
    delay(1000);

    pinMode(leftMotor1, OUTPUT);
    pinMode(leftMotor2, OUTPUT);
    pinMode(rightMotor1, OUTPUT);
    pinMode(rightMotor2, OUTPUT);
    digitalWrite(leftMotor1, LOW);
    digitalWrite(leftMotor2, LOW);
    digitalWrite(rightMotor1, LOW);
    digitalWrite(rightMotor2, LOW);

    ESP32PWM::allocateTimer(0);
    kickerServo.setPeriodHertz(50);
    kickerServo.attach(kickerPin, 1000, 2000);
    kickerServo.write(90);

    WiFi.softAP(ssid, password);
    WiFi.setTxPower(WIFI_POWER_11dBm);
    WiFi.setSleep(false);
    Serial.print("SoccerBot Wi-Fi IP: ");
    Serial.println(WiFi.softAPIP());

    server.on("/", []() {
        server.sendHeader("Cache-Control", "no-store, no-cache, must-revalidate");
        server.send(200, "text/html", htmlPage);
    });
    server.on("/forward", []() { moveForward(); server.send(200); });
    server.on("/backward", []() { moveBackward(); server.send(200); });
    server.on("/left", []() { turnLeft(); server.send(200); });
    server.on("/right", []() { turnRight(); server.send(200); });
    server.on("/stop", []() { stopMoving(); server.send(200); });
    server.on("/kick", []() { kicking(); server.send(200); });
    server.on("/kicker_stop", []() { stopKick(); server.send(200); });
    server.on("/setSpeed", []() {
        if (server.hasArg("val")) {
            currentSpeed = constrain(server.arg("val").toInt(), 0, 255);
        }
        server.send(200);
    });

    server.begin();
    Serial.println("Controller ready.");
}

void loop() {
    server.handleClient();

    // A missed stop or interrupted Wi-Fi must not leave motors running.
    if (isMoving && (millis() - lastMoveTime > TIMEOUT)) {
        stopMoving();
    }
}

import React, { useEffect, useRef, useState } from "react";
import {
  View,
  StyleSheet,
  Text,
  TouchableOpacity,
  Platform,
  Animated,
} from "react-native";
import { WebView } from "react-native-webview";
import * as ScreenOrientation from "expo-screen-orientation";

const IP = "192.168.1.90";

export default function App() {
  const ws = useRef(null);
  const [connected, setConnected] = useState(false);
  const [drawerOpen, setDrawerOpen] = useState(false);
  const drawerAnim = useRef(new Animated.Value(0)).current;
  const intervalRef = useRef({});

  const [servoPositions, setServoPositions] = useState({
    1: 90,
    2: 90,
    3: 90,
    4: 90,
  });

  useEffect(() => {
    // Força a orientação horizontal
    ScreenOrientation.lockAsync(ScreenOrientation.OrientationLock.LANDSCAPE);

    connectWebSocket();

    return () => {
      if (ws.current) ws.current.close();
      Object.values(intervalRef.current).forEach(clearInterval);
    };
  }, []);

  const connectWebSocket = () => {
    ws.current = new WebSocket(`ws://${IP}:81/ws`);

    ws.current.onopen = () => setConnected(true);

    ws.current.onclose = () => {
      setConnected(false);
      setTimeout(connectWebSocket, 3000);
    };
  };

  const send = (servo, value) => {
    const v = Math.max(0, Math.min(180, value));

    // atualiza UI imediatamente
    setServoPositions((prev) => ({ ...prev, [servo]: v }));

    // envia em tempo real
    if (ws.current && ws.current.readyState === 1) {
      ws.current.send(`${servo}:${Math.floor(v)}`);
    }
  };

  const startMove = (servo, direction) => {
    if (intervalRef.current[servo]) return;

    intervalRef.current[servo] = setInterval(() => {
      setServoPositions((prev) => {
        let next = prev[servo] + direction;
        next = Math.max(0, Math.min(180, next));

        // envia direto aqui (IMPORTANTE)
        if (ws.current && ws.current.readyState === 1) {
          ws.current.send(`${servo}:${Math.floor(next)}`);
        }

        return { ...prev, [servo]: next };
      });
    }, 60); // mais rápido e fluido
  };

  const stopMove = (servo) => {
    if (intervalRef.current[servo]) {
      clearInterval(intervalRef.current[servo]);
      intervalRef.current[servo] = null;
    }
  };

  const toggleControl = () => {
    Animated.timing(drawerAnim, {
      toValue: drawerOpen ? 0 : 1,
      duration: 300,
      useNativeDriver: false,
    }).start();
    setDrawerOpen(!drawerOpen);
  };

  return (
    <View style={styles.container}>
      <WebView source={{ uri: `http://${IP}` }} style={styles.video} />

      <View style={styles.statusBar}>
        <View
          style={[
            styles.dot,
            { backgroundColor: connected ? "#4CAF50" : "#f44336" },
          ]}
        />
        <Text style={styles.statusText}>
          {connected ? "Online" : "Offline"}
        </Text>
      </View>

      <TouchableOpacity style={styles.drawerButton} onPress={toggleControl}>
        <Text style={styles.drawerButtonText}>🎮</Text>
      </TouchableOpacity>

      <Animated.View
        style={[
          styles.controlPanel,
          {
            transform: [
              {
                translateY: drawerAnim.interpolate({
                  inputRange: [0, 1],
                  outputRange: [400, 10],
                }),
              },
            ],
          },
        ]}
      >
        <View style={styles.servoGrid}>
          {[1, 2, 3, 4].map((servo) => (
            <View key={servo} style={styles.servoColumn}>
              <Text style={styles.servoTitle}>Servo {servo}</Text>
              <Text style={styles.servoValue}>{servoPositions[servo]}°</Text>

              <View style={styles.controlButtons}>
                <TouchableOpacity
                  style={styles.controlButton}
                  onPressIn={() => startMove(servo, -1)}
                  onPressOut={() => stopMove(servo)}
                >
                  <Text style={styles.buttonText}>−</Text>
                </TouchableOpacity>

                <TouchableOpacity
                  style={styles.controlButton}
                  onPressIn={() => startMove(servo, +1)}
                  onPressOut={() => stopMove(servo)}
                >
                  <Text style={styles.buttonText}>+</Text>
                </TouchableOpacity>
              </View>
            </View>
          ))}
        </View>
      </Animated.View>
    </View>
  );
}

const styles = StyleSheet.create({
  container: {
    flex: 1,
    backgroundColor: "#000",
  },

  video: {
    position: "absolute",
    width: "100%",
    height: "100%",
  },

  statusBar: {
    position: "absolute",
    top: Platform.OS === "ios" ? 50 : 20,
    right: 15,
    flexDirection: "row",
    alignItems: "center",
    backgroundColor: "rgba(0,0,0,0.5)",
    padding: 8,
    borderRadius: 20,
    zIndex: 10,
  },

  dot: {
    width: 8,
    height: 8,
    borderRadius: 4,
    marginRight: 6,
  },

  statusText: {
    color: "white",
    fontSize: 12,
  },

  controlPanel: {
    position: "absolute",
    bottom: 0,
    width: "100%",
    height: "35%",
    backgroundColor: "rgba(24, 22, 22, 0.359)",
    borderTopWidth: 2,
    borderTopColor: "rgba(255,255,255,0.3)",
    zIndex: 20,
  },

  drawerButton: {
    position: "absolute",
    bottom: "37%",
    left: 15,
    backgroundColor: "rgba(47, 44, 44, 0.689)",
    paddingVertical: 12,
    paddingHorizontal: 14,
    borderRadius: 12,
    zIndex: 25,
    elevation: 5,
  },

  drawerButtonText: {
    fontSize: 24,
  },

  servoGrid: {
    flex: 1,
    flexDirection: "row",
    justifyContent: "space-around",
    alignItems: "center",
    paddingHorizontal: 15,
  },

  servoColumn: {
    flex: 1,
    alignItems: "center",
    justifyContent: "center",
    backgroundColor: "rgba(255, 255, 255, 0.15)",
    borderRadius: 12,
    paddingVertical: 12,
    paddingHorizontal: 8,
    marginHorizontal: 8,
    borderWidth: 1,
    borderColor: "rgba(188, 178, 178, 0.15)",
  },

  servoTitle: {
    color: "white",
    fontSize: 13,
    fontWeight: "bold",
    marginBottom: 6,
  },

  servoValue: {
    color: "#ffffff",
    fontSize: 18,
    fontWeight: "bold",
    marginBottom: 12,
  },

  controlButtons: {
    flexDirection: "row",
    gap: 8,
  },

  controlButton: {
    backgroundColor: "#5b5858f7",
    paddingVertical: 10,
    paddingHorizontal: 14,
    borderRadius: 8,
  },

  buttonText: {
    color: "white",
    fontSize: 18,
    fontWeight: "bold",
  },
});

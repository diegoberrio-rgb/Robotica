import rclpy
from rclpy.node import Node
from geometry_msgs.msg import Twist
from std_msgs.msg import Bool
from nav_msgs.msg import Odometry
import math
import time

class AutoSumo(Node):
    def __init__(self):
        super().__init__('auto_sumo')
        self.pub = self.create_publisher(Twist, '/cmd_vel', 10)

        self.line_detected = False
        self.vx  = 0.0
        self.wz  = 0.0  # velocidad angular real

        self.create_subscription(Bool,     '/line_detected', self.line_callback, 10)
        self.create_subscription(Odometry, '/odom',          self.odom_callback, 10)

        self.timer       = self.create_timer(0.1, self.run)
        self.start_time  = time.time()
        self.delay       = 5.0
        self.escape_time = 0.0
        self.attack_time = 0.0
        self.search_time = 0.0   # tiempo buscando antes de intentar ataque
        self.ATTACK_HOLD  = 2.0
        self.SEARCH_CYCLE = 1.5  # cada 1.5s da un golpe hacia adelante

        self.VEL_ATAQUE       = -0.8
        self.VEL_ESCAPE       =  0.5
        self.VEL_BUSQUEDA_ANG = -5.0

    def line_callback(self, msg):
        self.line_detected = msg.data

    def odom_callback(self, msg):
        self.vx = msg.twist.twist.linear.x
        self.wz = msg.twist.twist.angular.z

    def run(self):
        msg = Twist()
        now = time.time()

        # ⏳ ESPERA INICIAL
        if now - self.start_time < self.delay:
            self.pub.publish(msg)
            return

        # 🚨 ESCAPE
        if self.line_detected:
            self.escape_time = now + 0.8

        if now < self.escape_time:
            msg.linear.x  =  self.VEL_ESCAPE
            msg.angular.z =  2.0
            self.get_logger().info('🚨 ESCAPE')
            self.pub.publish(msg)
            return

        attacking = now < self.attack_time

        if attacking:
            msg.linear.x  = self.VEL_ATAQUE
            msg.angular.z = 0.0

            # si choca (velocidad casi 0 mientras manda ataque) renueva ataque
            if abs(self.vx) < 0.05:
                self.attack_time = now + self.ATTACK_HOLD

            self.get_logger().info(f'⚔️  ATACANDO vx:{self.vx:.2f}')

        else:
            # BÚSQUEDA — cada SEARCH_CYCLE segundos intenta un golpe al frente
            if now - self.search_time > self.SEARCH_CYCLE:
                self.search_time = now
                self.attack_time = now + 0.4  # golpe corto de 0.4s
                self.get_logger().info('🎯 INTENTANDO golpe')
            else:
                msg.linear.x  = 0.0
                msg.angular.z = self.VEL_BUSQUEDA_ANG
                self.get_logger().info('🔍 BUSCANDO')

        self.pub.publish(msg)

def main():
    rclpy.init()
    node = AutoSumo()
    rclpy.spin(node)
    node.destroy_node()
    rclpy.shutdown()
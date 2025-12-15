#include <chrono>
#include <functional>
#include <memory>
#include <string>

#include "rclcpp/rclcpp.hpp"
#include "nav_msgs/msg/path.hpp"
#include "geometry_msgs/msg/twist.hpp"
#include "turtlesim/msg/pose.hpp"

class TurtleFollower : public rclcpp::Node
{
public:
  TurtleFollower() : Node("lane_boundary_subscriber")
  {
    // Subscribe to lane_boundary_middle
    subscription_middle_ = this->create_subscription<nav_msgs::msg::Path>(
      "lane_boundary_middle", 10,
      std::bind(&TurtleFollower::middle_callback, this, std::placeholders::_1));

    // Subscribe to turtle1/pose
    pose_subscription_ = this->create_subscription<turtlesim::msg::Pose>(
      "/turtle1/pose", 10,
      std::bind(&TurtleFollower::pose_callback, this, std::placeholders::_1));

    // Initialize publisher for turtle1/cmd_vel
    twist_publisher_ = this->create_publisher<geometry_msgs::msg::Twist>(
      "/turtle1/cmd_vel", 10);
  }

private:
  void middle_callback(const nav_msgs::msg::Path::SharedPtr msg)
  {
    _middle_path = msg;
  }

  // Callback for lane_boundary_middle
  void pose_callback(const turtlesim::msg::Pose::SharedPtr msg)
  {
    double lookahead_distance = 6.0;
    double k_angle = 10.0;
    double k_distance = 2.0;

    if (!_middle_path || _middle_path->poses.empty()) {
      RCLCPP_WARN(this->get_logger(), "Middle path is not available or empty");
      return;
    }

    // Get lookahead target pose
    int lookahead_index = find_lookahead_index(_middle_path, msg->x, msg->y, lookahead_distance);
    auto target_pose = _middle_path->poses[lookahead_index].pose;

    if (lookahead_index != prev_lookahead_index) {
      RCLCPP_INFO(this->get_logger(), "Updated lookahead index: %d", lookahead_index);
      prev_lookahead_index = lookahead_index;
    }

    // Calculate the distance and angle to the target pose
    double dx = target_pose.position.x - msg->x;
    double dy = target_pose.position.y - msg->y;
    double distance = std::sqrt(dx * dx + dy * dy);
    double angle_to_target = std::atan2(dy, dx);

    double angle_error = angle_to_target - msg->theta;
    while (angle_error > M_PI) {
      angle_error -= 2.0 * M_PI;
    }
    while (angle_error < -M_PI) {
      angle_error += 2.0 * M_PI;
    } 

    // Calculate the angular velocity to align the turtle with the target pose
    double angular_velocity = k_angle * (angle_error);

    // Calculate the linear velocity to move the turtle towards the target pose
    double linear_velocity = 40.0;

    // Publish the velocity command
    auto velocity_msg = geometry_msgs::msg::Twist();
    velocity_msg.linear.x = linear_velocity;
    velocity_msg.angular.z = angular_velocity;
    twist_publisher_->publish(velocity_msg);

    // Decide if we need to move to the next target
    // if (distance < 0.5 && _current_target_index < static_cast<int>(_middle_path->poses.size()) - 1) {
    //   _current_target_index++;
    //   RCLCPP_INFO(this->get_logger(), "Moving to next target index: %d", _current_target_index);
    // }
  }

  int find_lookahead_index(const nav_msgs::msg::Path::SharedPtr path, 
                         double current_x, double current_y, double L) {  
    
    // First, find the point closest to the turtle (Projection Point)
    int _closest_index = 0;
    double min_dist_to_path = std::numeric_limits<double>::max();
    for (size_t i = 0; i < path->poses.size(); ++i) {
      double dist_sq = std::pow(path->poses[i].pose.position.x - current_x, 2) + 
                       std::pow(path->poses[i].pose.position.y - current_y, 2);
      if (std::sqrt(dist_sq) < min_dist_to_path) {
        min_dist_to_path = std::sqrt(dist_sq);
        _closest_index = i;
      }
    }

    // Second, search *forward* from the projection point for the Lookahead Distance L
    for (size_t i = _closest_index+1; i < path->poses.size() + _closest_index; ++i) {
      size_t wrapped_index = i % path->poses.size(); // Wrap around the path
      double dist_to_turtle_sq = std::pow(path->poses[wrapped_index].pose.position.x - current_x, 2) + 
                                 std::pow(path->poses[wrapped_index].pose.position.y - current_y, 2);
        
        // When the path point is at or past the lookahead distance L, that's our target.
      if (std::sqrt(dist_to_turtle_sq) >= L) {
        return wrapped_index;
      }
    }

    RCLCPP_WARN(this->get_logger(), "Lookahead point not found within path!");
    return 0;
  }

  rclcpp::Subscription<nav_msgs::msg::Path>::SharedPtr subscription_middle_;
  rclcpp::Subscription<turtlesim::msg::Pose>::SharedPtr pose_subscription_;
  
  rclcpp::Publisher<geometry_msgs::msg::Twist>::SharedPtr twist_publisher_;
  nav_msgs::msg::Path::SharedPtr _middle_path;

  int prev_lookahead_index = 0;

};

int main(int argc, char *argv[])
{
  rclcpp::init(argc, argv);
  //rclcpp::spin(std::make_shared<LaneBoundarySubscriber>());
  rclcpp::spin(std::make_shared<TurtleFollower>());
  rclcpp::shutdown();
  return 0;
}
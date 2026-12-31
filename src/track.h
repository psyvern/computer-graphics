#pragma once

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

#include "types.h"
#include <deque>
#include <memory>
#include <random>
#include <span>
#include <string>
#include <utility>
#include <vector>

struct BezierKnot {
	glm::vec3 point;
	glm::vec3 leftHandle;
	glm::vec3 rightHandle;
	float tilt;
};

struct BezierKnot2D {
	glm::vec2 point;
	glm::vec2 leftHandle;
	glm::vec2 rightHandle;
};

struct TrackNode {
	glm::vec3 position;
	glm::vec3 forward;

	glm::vec3 tiltedUp;
	glm::vec3 baseUp;

	glm::vec3 right;

	float tilt;
	float distance;
};

struct TrackVertex {
	glm::vec3 position;
	glm::vec3 normal;
	glm::vec2 uv;
	glm::vec2 trackCoordinates;
};

struct ProfilePoint {
	glm::vec2 position;
	glm::vec2 normal;
	float u;
};

struct ProfileContact {
	unsigned int index;
	float positionAlongProfile;
	float signedDistance;
	glm::vec2 position;
	glm::vec2 normal;
	float overshoot;
};

struct TrackContact {
	unsigned int index;
	float lambda;
	float positionAlongProfile;
	float distance;
	glm::vec3 position;
    glm::quat base_orientation;
    glm::quat orientation;
	float tilt;
	float overshoot;

    glm::vec3 forward() const { return orientation * glm::vec3(0, 0, -1); }
    glm::vec3 up() const { return orientation * glm::vec3(0, 1, 0); }

    float t() const { return index + lambda; }
    float s() const { return positionAlongProfile; }
};

struct TrackCursor {
	unsigned int segment = 0;	/* The ID of the PlacedSegment */
	unsigned int node = 0;	/* The ID of the TrackNode within the segment */
};

struct TrackSegmentProperties {
	float weight = 1.0f;	/* Determines how common a TrackSegment is */
};

class TrackSegment {

private:

	std::vector<BezierKnot> knots;
	std::vector<TrackNode> nodes;
	TrackSegmentProperties properties;

	void build(int samplesPerCurve);

	float evaluateTilt(unsigned int i, float t) const;
	
public:

	TrackSegment(std::vector<BezierKnot> knots, TrackSegmentProperties props, int samplesPerCurve = 32);
	static TrackSegment fromFile(const std::string& path, int samplesPerCurve = 32);
	static TrackSegment fromData(const std::span<const u8>& data, int samplesPerCurve = 32);

	const std::vector<TrackNode>& getNodes() const { return nodes; }
	const TrackSegmentProperties& getProperties() const { return properties; }
	
	TrackNode evaluateBezierPoint(const BezierKnot& a, const BezierKnot& b, float t);
	TrackNode applyParallelTransport(TrackNode current, TrackNode previous);
	float evaluateTilt(int i, float t) const;
	TrackNode applyTilt(TrackNode current);
};

class TrackProfile {

private:

	std::vector<BezierKnot2D> knots;
	std::vector<ProfilePoint> points;
	bool loop = false;
	float width = 0.0f;

	void build(int samplesPerCurve);

public:

	TrackProfile() = default;
	TrackProfile(std::vector<BezierKnot2D> knots, bool loop, int samplesPerCurve);
	static TrackProfile fromFile(const std::string& path, int samplesPerCurve = 32);
	static TrackProfile fromData(const std::span<const u8>& path, int samplesPerCurve = 32);

	const std::vector<ProfilePoint>& getPoints() const { return points; }
	bool isLoop() const { return loop; }
	float getWidth() const { return width; }

	ProfilePoint evaluateBezierPoints(const BezierKnot2D& a, const BezierKnot2D& b, float t);
	ProfileContact getProfileContact(glm::vec2 point) const;
	ProfilePoint pointAtU(float u) const;
};

struct TrackHole {
	float distance;		// Local distance along the segment
	float u;			// Local distance along the profile
	float radius;

	TrackHole toWorld(float distanceFromStart) const {
		return { distance + distanceFromStart, u, radius };
	}
};

/**
 * Contains an actively placed TrackSegment with its TrackProfile
 */
struct PlacedSegment {
	unsigned int id;
	std::shared_ptr<const TrackSegment> segment;
	std::shared_ptr<const TrackProfile> profile;
	glm::mat4 toWorld, toLocal;
	float distanceFromStart;
	std::vector<TrackHole> holes;

	TrackNode nodeToWorld(const TrackNode& node) const {
		return {
			toWorld * glm::vec4(node.position, 1.0f),
			toWorld * glm::vec4(node.forward, 0.0f),
			toWorld * glm::vec4(node.tiltedUp, 0.0f),
			toWorld * glm::vec4(node.baseUp, 0.0f),
			toWorld * glm::vec4(node.right, 0.0f),
			node.tilt,
			node.distance + distanceFromStart
		};
	};

	TrackNode nodeToLocal(const TrackNode& node) const {
		return {
			toLocal * glm::vec4(node.position, 1.0f),
			toLocal * glm::vec4(node.forward, 0.0f),
			toLocal * glm::vec4(node.tiltedUp, 0.0f),
			toLocal * glm::vec4(node.baseUp, 0.0f),
			toLocal * glm::vec4(node.right, 0.0f),
			node.tilt,
			node.distance
		};
	};
};

class TrackMesh {

private:

	std::vector<TrackVertex> vertices;
	std::vector<unsigned int> indices;

public:

	TrackMesh(const std::vector<TrackNode>& nodes, const TrackProfile& profile);

	const std::vector<TrackVertex>& getVertices() const { return vertices; };
	const std::vector<unsigned int>& getIndices() const { return indices; };
};

class Track {

private:
	std::deque<PlacedSegment> placedSegments;
	unsigned int nextId = 0;

public:

	Track() = default;

	const TrackNode getFirstNode() const { 
		const PlacedSegment& first = placedSegments.front();
		return first.nodeToWorld(first.segment->getNodes().front()); 
	}

	const PlacedSegment& getSegment(const unsigned int id) const { return placedSegments.at(id); }
	const PlacedSegment& getLastPlacedSegment() const { return placedSegments.back(); }
	PlacedSegment& getLastPlacedSegment() { return placedSegments.back(); }

	TrackContact locate(const glm::vec3& worldPosition, TrackCursor& cursor) const;

	std::tuple<std::vector<float>, std::vector<unsigned int>> mesh(const TrackCursor& cursor) const;

	void append(std::shared_ptr<const TrackSegment> segment, std::shared_ptr<const TrackProfile> profile);
	bool updateTrack(unsigned int previousSegment, unsigned int currentSegment, 
		const std::shared_ptr<const TrackSegment>& nextSegment, const std::shared_ptr<const TrackProfile>& nextProfile);

	std::pair<glm::vec3, glm::quat> respawn(TrackCursor& cursor, int penalty) const;

	float distanceAt(const TrackCursor& cursor) const {
		const PlacedSegment& seg = placedSegments.at(cursor.segment);
		const std::vector<TrackNode>& nodes = seg.segment->getNodes();
		return seg.distanceFromStart + nodes[std::min(cursor.node, (unsigned int)nodes.size() - 1)].distance;
	}

	std::vector<TrackHole> getHolesAroundCursor(const TrackCursor& cursor) const;
	void addHoleObstacle(PlacedSegment& seg, const TrackHole& hole);
};

class TrackGenerator {

private:
	
	std::vector<std::shared_ptr<const TrackSegment>> segments;
	std::vector<std::shared_ptr<const TrackProfile>> profiles;

	std::mt19937 gen;

public:
	
	TrackGenerator() = default;
	TrackGenerator(
		u32 seed,
		std::vector<std::shared_ptr<const TrackSegment>> segments,
		std::vector<std::shared_ptr<const TrackProfile>> profiles
	) : gen(seed), segments(std::move(segments)), profiles(std::move(profiles)) { };

	void addSegment(const std::shared_ptr<const TrackSegment>& segment) { segments.push_back(segment); };
	std::pair<std::shared_ptr<const TrackSegment>, std::shared_ptr<const TrackProfile>> next();
	static TrackGenerator fromDirectory(u32 seed, const std::string& segmentsPath, const std::string& profilesPath);
};

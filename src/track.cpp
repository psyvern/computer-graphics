#include "track.h"

#include <fstream>
#include <spanstream>
#include <sstream>
#include <filesystem>

#include <glm/gtc/matrix_transform.hpp>
#include <glm/geometric.hpp>

#include <tuple>

/* Compatible with **only one** track segment */
#define LOOP_TRACK_FLAG false

TrackNode TrackSegment::evaluateBezierPoint(const BezierKnot& a, const BezierKnot& b, float t) {
	float one_minus_t = 1.0f - t;
	float one_minus_t_squared = one_minus_t * one_minus_t;
	float one_minus_t_cubed = one_minus_t_squared * one_minus_t;

	float t_squared = t * t;
	float t_cubed = t_squared * t;

	struct TrackNode node;

	/* Calculate position using cubic Bezier formula */
	node.position = one_minus_t_cubed * a.point +
		3 * one_minus_t_squared * t * a.rightHandle +
		3 * one_minus_t * t_squared * b.leftHandle +
		t_cubed * b.point;

	/* Calculate forward vector as the tangent (derivative) of the cubic Bezier formula */
	glm::vec3 derivative = 3 * one_minus_t_squared * (a.rightHandle - a.point) +
		6 * one_minus_t * t * (b.leftHandle - a.rightHandle) +
		3 * t_squared * (b.point - b.leftHandle);

	node.forward = (glm::length(derivative) < 1e-6f) ? 
		glm::normalize(b.point - a.point) :
		glm::normalize(derivative);

	/* Calculate tilt as linear interpulation between the two points */
	node.tilt = one_minus_t * a.tilt + t * b.tilt;

	return node;
}

static glm::vec3 rotateRodrigues(glm::vec3 previous, glm::vec3 axis, float angle) {
	float cosine = glm::cos(angle);

	glm::vec3 rotated = previous * cosine +
		glm::cross(axis, previous) * glm::sin(angle) +
		axis * glm::dot(axis, previous) * (1 - cosine);

	return rotated;
}

TrackNode TrackSegment::applyParallelTransport(TrackNode current, TrackNode previous) {
	glm::vec3 rotationAxis = glm::cross(previous.forward, current.forward);
	float length = glm::length(rotationAxis);

	if (length < 1e-6f) {
		// Keep same up and right if the two forward vectors are almost hidentical
		current.baseUp = previous.baseUp;
	} else {
		float angle = glm::atan(length, glm::dot(previous.forward, current.forward));
		current.baseUp = glm::normalize(rotateRodrigues(previous.baseUp, rotationAxis / length, angle));
	}
	
	current.right = glm::normalize(glm::cross(current.forward, current.baseUp));
	return current;
}

TrackNode TrackSegment::applyTilt(TrackNode current) {
	float sineTilt = glm::sin(current.tilt);
	float cosineTilt = glm::cos(current.tilt);

	glm::vec3 tiltedRight = current.right * cosineTilt + current.baseUp * sineTilt;
	glm::vec3 tiltedUp = current.baseUp * cosineTilt - current.right * sineTilt;

	current.right = tiltedRight;
	current.tiltedUp = tiltedUp;

	return current;
}

static std::tuple<std::vector<BezierKnot>, TrackSegmentProperties> segment_from_stream(std::istream& file) {
	std::vector<BezierKnot> knots;
	TrackSegmentProperties props{};
	std::string line;

	while (std::getline(file, line)) {
		if (line.empty() || line[0] == '#') continue;

		if (line[0] == '@') {
			std::istringstream ss(line);
			
			std::string directive;
			ss >> directive;

			if (directive == "@weight") {
				ss >> props.weight;
			} else if (directive == "@tag") {
				
			}			
			// TODO: add other directives
			continue;
		}

		std::istringstream ss(line);
		BezierKnot k;
		float tiltDegrees;

		ss >> k.point.x >> k.point.y >> k.point.z >>
			k.leftHandle.x >> k.leftHandle.y >> k.leftHandle.z >>
			k.rightHandle.x >> k.rightHandle.y >> k.rightHandle.z >>
			tiltDegrees;

		k.tilt = glm::radians(tiltDegrees);
		knots.push_back(k);
	}

	return { std::move(knots), props }; 
}

TrackSegment::TrackSegment(std::vector<BezierKnot> knots, TrackSegmentProperties props, int samplesPerCurve) : knots(std::move(knots)), properties(std::move(props)) {
	if (this->knots.size() < 2) throw std::invalid_argument("Not enough knots to create a TrackSegment");
	if (samplesPerCurve < 1) samplesPerCurve = 1;
	build(samplesPerCurve);
}

TrackSegment TrackSegment::fromFile(const std::string& path, int samplesPerCurve) {
	auto stream = std::ifstream(path);
	if (!stream) throw std::runtime_error("File " + path + " cannot be opened.");

	auto [knots, props] = segment_from_stream(stream);
	return TrackSegment(knots, props, samplesPerCurve);
}

TrackSegment TrackSegment::fromData(const std::span<const u8>& data, int samplesPerCurve) {
	auto stream = std::ispanstream(reinterpret_cast<const std::span<char>&>(data));

	auto [knots, props] = segment_from_stream(stream);
	return TrackSegment(knots, props, samplesPerCurve);
}

float TrackSegment::evaluateTilt(int i, float t) const {
	const int n = knots.size();

	auto tiltAt = [&](int k) {
		if (k < 0) k = -k;					// Mirror around k = 0 -> -1 becomes +1
		if (k >= n) k = 2 * (n - 1) - k;	// Mirror around k = n - 1 -> n becomes n-2
		return knots[k].tilt;
	};

	float t_squared = t * t;
	float t_cubed = t_squared * t;
	glm::vec4 G(tiltAt(i - 1), tiltAt(i), tiltAt(i + 1), tiltAt(i + 2));
	glm::vec4 T(t_cubed, t_squared, t, 1.0f);

	// Catmull-Rom interpulation matrix
	constexpr glm::mat4 CR(
		-0.5f,  1.5f, -1.5f,  0.5f,
		 1.0f, -2.5f,  2.0f, -0.5f,
		-0.5f,  0.0f,  0.5f,  0.0f,
		 0.0f,  1.0f,  0.0f,  0.0f
	);

	return glm::dot(G, CR * T);
}

void TrackSegment::build(int samplesPerCurve) {
	nodes.clear();

	TrackNode prev{};
	bool first = true;

	for (int i = 0; i < knots.size() - 1; ++i) {
		bool last = (i == knots.size() - 2);
		for (int j = 0; j < samplesPerCurve + last; ++j) {
			float t = float(j) / samplesPerCurve;

			TrackNode node = evaluateBezierPoint(knots[i], knots[i + 1], t);
			node.tilt = evaluateTilt(i, t);

			if (first) {
				glm::vec3 worldUp(0, 1, 0);

				// Assume the track node doesn't start vertically
				node.baseUp = glm::normalize(worldUp - node.forward * glm::dot(worldUp, node.forward));
				node.right = glm::cross(node.forward, node.baseUp);
				node.distance = 0.0f;
				first = false;
			} else {
				node.distance = prev.distance + glm::length(node.position - prev.position);
				node = applyParallelTransport(node, prev);
			}

			prev = node;
			nodes.push_back(applyTilt(node));
		}
	}
}

TrackMesh::TrackMesh(const std::vector<TrackNode>& nodes, const TrackProfile& profile) {
	if (nodes.size() < 2) return;

	const std::vector<ProfilePoint>& points = profile.getPoints();
	float width = profile.getWidth();
	const float trackTextureAspectRatio = 2.0f;
	
	for (int i = 0; i < nodes.size(); i++) {
		const TrackNode& n = nodes[i];
		for (int j = 0; j < points.size(); ++j) {
			const ProfilePoint& p = points[j];
			TrackVertex v;

			v.position = n.position + n.right * p.position.x + n.tiltedUp * p.position.y;
			v.normal = n.right * p.normal.x + n.tiltedUp * p.normal.y;
			v.uv = glm::vec2(p.u / width, n.distance * trackTextureAspectRatio / width);
			v.trackCoordinates = glm::vec2(p.u, n.distance);
			vertices.push_back(v);
		}
	}

	int P = points.size();
	for (int i = 0; i < nodes.size() - 1; ++i) {
		for (int j = 0; j < P - 1; ++j) {
			unsigned int a = i * P + j;
			unsigned int b = i * P + j + 1;
			unsigned int c = (i + 1) * P + j;
			unsigned int d = (i + 1) * P + j + 1;

			indices.insert(indices.end(), { a, b, c, b, d, c });
		}
	}
}

TrackProfile::TrackProfile(std::vector<BezierKnot2D> knots, bool loop, int samplesPerCurve) : knots(std::move(knots)) { 
	this->loop = loop;
	build(samplesPerCurve);
}

TrackProfile profile_from_stream(std::istream& stream, int samplesPerCurve) {
	std::vector<BezierKnot2D> knots;
	std::string line;
	bool loop = false;

	std::getline(stream, line);
	std::istringstream ss(line);
	ss >> loop;	

	while (std::getline(stream, line)) {
		if (line.empty() || line[0] == '#') continue;

		std::istringstream ss(line);
		BezierKnot2D k;

		ss >> k.point.x >> k.point.y >>
			k.leftHandle.x >> k.leftHandle.y >>
			k.rightHandle.x >> k.rightHandle.y;

		knots.push_back(k);
	}

	return { std::move(knots), loop, samplesPerCurve };
}

TrackProfile TrackProfile::fromFile(const std::string& path, int samplesPerCurve) {
	auto stream = std::ifstream(path);
	if (!stream) throw std::runtime_error("File " + path + " cannot be opened.");
	return profile_from_stream(stream, samplesPerCurve);
}

TrackProfile TrackProfile::fromData(const std::span<const u8>& data, int samplesPerCurve) {
	auto stream = std::spanstream(reinterpret_cast<const std::span<char>&>(data));
	return profile_from_stream(stream, samplesPerCurve);
}

ProfilePoint TrackProfile::evaluateBezierPoints(const BezierKnot2D& a, const BezierKnot2D& b, float t) {
	float one_minus_t = 1.0f - t;
	float one_minus_t_squared = one_minus_t * one_minus_t;
	float one_minus_t_cubed = one_minus_t_squared * one_minus_t;

	float t_squared = t * t;
	float t_cubed = t_squared * t;
	
	ProfilePoint point;

	point.position = one_minus_t_cubed * a.point +
		3 * one_minus_t_squared * t * a.rightHandle +
		3 * one_minus_t * t_squared * b.leftHandle +
		t_cubed * b.point;

	glm::vec2 derivative = 3 * one_minus_t_squared * (a.rightHandle - a.point) +
		6 * one_minus_t * t * (b.leftHandle - a.rightHandle) +
		3 * t_squared * (b.point - b.leftHandle);

	derivative = (glm::dot(derivative, derivative) < 1e-6) ? b.point - a.point : glm::normalize(derivative);
	point.normal = glm::vec2(-derivative.y, derivative.x);

	return point;
}

void TrackProfile::build(int samplesPerCurve) {
	points.clear();

	ProfilePoint prev;
	
	// TODO handle looping

	std::vector<BezierKnot2D> knotsCopy = knots;
	if (loop) knotsCopy.insert(knotsCopy.end(), knots[0]);
	
	float distance = 0.0f;
	for (int i = 0; i < knotsCopy.size() - 1; ++i) {
		bool last = (i == knotsCopy.size() - 2);
		for (int j = 0; j < samplesPerCurve + last; ++j) {
			float t = (float)j / samplesPerCurve;

			ProfilePoint point = evaluateBezierPoints(knotsCopy[i], knotsCopy[i + 1], t);
			
			if (j > 0) { distance += glm::length(point.position - prev.position); }
			point.u = distance;

			points.push_back(point);
			prev = point;
		}
	}

	width = distance;
}

ProfileContact TrackProfile::getProfileContact(glm::vec2 point) const {

	ProfileContact contact{};

	float bestDistanceSquared = FLT_MAX;
	unsigned int bestIndex = 0;
	float best_t = 0.0f, bestRawT, bestLength;

	for (int i = 0; i < points.size() - 1; ++i) {
		const ProfilePoint& current = points[i];
		const ProfilePoint& next = points[i + 1];

		glm::vec2 dir(next.position - current.position);
		float dd = glm::dot(dir, dir);
		float raw_t = (dd > 1e-12) ? glm::dot(point - current.position, dir) / dd : 0;
		float t = glm::clamp(raw_t, 0.0f, 1.0f);
		
		glm::vec2 diff = point - (current.position + t * dir);
		float distanceSquared = glm::dot(diff, diff);

		if (distanceSquared < bestDistanceSquared) {
			bestDistanceSquared = distanceSquared;
			bestIndex = i;
			best_t = t;
			bestRawT = raw_t;
			bestLength = glm::length(dir);
		}
	}

	const ProfilePoint& a = points[bestIndex];
	const ProfilePoint& b = points[bestIndex + 1];

	float one_minus_best_t = 1.0f - best_t;

	contact.index = bestIndex;
	contact.position = one_minus_best_t * a.position + best_t * b.position;
	contact.normal = glm::normalize(one_minus_best_t * a.normal + best_t * b.normal);
	contact.positionAlongProfile = one_minus_best_t * a.u + best_t * b.u;
	contact.signedDistance = glm::dot(point - contact.position, contact.normal);

	if (!loop) {
		if (bestIndex == 0 && bestRawT < 0.0f)
			contact.overshoot = -bestRawT * bestLength;
		else if (bestIndex + 2 == points.size() && bestRawT > 1.0f)
			contact.overshoot = (bestRawT - 1.0f) * bestLength;
		else
			contact.overshoot = 0.0f;
	}

	return contact;
}

ProfilePoint TrackProfile::pointAtU(float u) const {
	if (u <= points.front().u) return points.front();

	for (int i = 0; i < points.size() - 1; ++i) {
		if (u <= points[i + 1].u) {
			float diff = points[i + 1].u - points[i].u;
			float t = (diff > 1e-6f) ? (u - points[i].u) / diff : 0.0f;

			ProfilePoint p;
			p.position = glm::mix(points[i].position, points[i + 1].position, t);
			p.normal = glm::normalize(glm::mix(points[i].normal, points[i + 1].normal, t));
			p.u = u;

			return p;
		}
	}

	return points.back();
}

TrackContact Track::locate(const glm::vec3& position, TrackCursor& cursor) const {
	bool exit = true;
	glm::vec3 localPosition;
	unsigned int i;
	const PlacedSegment* currentSegment = nullptr;

	do {
		currentSegment = &placedSegments.at(cursor.segment);
		localPosition = (*currentSegment).toLocal * glm::vec4(position, 1.0f);
		const std::vector<TrackNode>& nodes = (*currentSegment).segment->getNodes();
	
		const unsigned int last = nodes.size() - 2;
		i = std::min(cursor.node, last);
	
		if (LOOP_TRACK_FLAG) {
			while (glm::dot(localPosition - nodes[i + 1].position, nodes[i + 1].forward) >= 0.0f) i = (i < last) ? i + 1 : 0;
			while (glm::dot(localPosition - nodes[i].position, nodes[i].forward) < 0.0f) i = (i > 0) ? i - 1 : last;
		} else {
			while (i < last && glm::dot(localPosition - nodes[i + 1].position, nodes[i + 1].forward) >= 0.0f) ++i;
			while (i > 0 && glm::dot(localPosition - nodes[i].position, nodes[i].forward) < 0.0f) --i;

			if (i == last && glm::dot(localPosition - nodes.back().position, nodes.back().forward) >= 0.0f) {
				if (cursor.segment == placedSegments.size() - 1) {
					exit = true;
				} else {
					cursor.segment++;
					cursor.node = 0;
					exit = false;
				}
			} else if (i == 0 && glm::dot(localPosition - nodes.front().position, nodes.front().forward) < 0.0f) {
				if (cursor.segment == 0) {
					exit = true;
				} else {
					cursor.segment--;
					cursor.node = placedSegments.at(cursor.segment).segment->getNodes().size() - 2;
					exit = false;
				}
			} else exit = true;
		}
	} while (!exit);

	const std::vector<TrackNode>& nodes = (*currentSegment).segment->getNodes();

	cursor.node = i;
	const TrackNode& current = nodes[i];
	const TrackNode& next = nodes[i + 1];

	float currentForwardOffset = glm::dot(localPosition - current.position, current.forward);
	float nextForwardOffset = glm::dot(localPosition - next.position, next.forward);

	float lambda = glm::clamp(
		currentForwardOffset / (currentForwardOffset - nextForwardOffset),
		0.0f,
		1.0f
	);

	float one_minus_lambda = 1.0f - lambda;
	glm::vec3 pos = one_minus_lambda * current.position + lambda * next.position;
	glm::vec3 fwd = one_minus_lambda * current.forward + lambda * next.forward;
	fwd = (glm::dot(fwd, fwd) > 1e-12f) ? glm::normalize(fwd) : current.forward;
	glm::vec3 worldForward = glm::normalize(glm::vec3(
		(*currentSegment).toWorld * glm::vec4(fwd, 0.0f)
	));
	glm::vec3 up = one_minus_lambda * current.tiltedUp + lambda * next.tiltedUp;
	up = glm::normalize(up - fwd * glm::dot(up, fwd)); /* Orthonormalization */
	glm::vec3 right = glm::cross(fwd, up);
	float tilt = glm::mix(current.tilt, next.tilt, lambda);

	glm::vec3 diff = localPosition - pos;
	glm::vec2 localPositionProfile(glm::dot(diff, right), glm::dot(diff, up));

	auto profile = (*currentSegment).profile;
	ProfileContact profileContact = profile->getProfileContact(localPositionProfile);

    auto normal = glm::vec3(
        (*currentSegment).toWorld *
        glm::vec4(
            glm::normalize(
                right * profileContact.normal.x + up * profileContact.normal.y
            ),
            0
        )
    );

    return {
        .index = i,
        .lambda = lambda,
        .positionAlongProfile = profileContact.positionAlongProfile,
        .distance = profileContact.signedDistance,
        .position = (*currentSegment).toWorld *
                    glm::vec4(
                        pos + right * profileContact.position.x +
                            up * profileContact.position.y,
                        1.0f
                    ),
        .base_orientation = glm::quatLookAt(
            glm::normalize(
                glm::vec3(currentSegment->toWorld * glm::vec4(fwd, 0))
            ),
            glm::normalize(
                glm::vec3(currentSegment->toWorld * glm::vec4(up, 0))
            )
        ),
        .orientation = glm::quatLookAt(worldForward, normal),
        .tilt = tilt,
        .overshoot = profileContact.overshoot,
    };
}

std::tuple<std::vector<float>, std::vector<unsigned int>> Track::mesh(const TrackCursor& cursor) const {
	std::vector<TrackNode> nodes;
	std::vector<float> mesh_vertex_data;
	std::vector<unsigned int> mesh_index_data;

	const int currentSegmentIdx = static_cast<int>(cursor.segment);
	const int forwardOffset = 1, backwardsOffset = 1;

	const int start = std::max(currentSegmentIdx - backwardsOffset, 0);
	const int end = std::min(static_cast<int>(placedSegments.size()) - 1, currentSegmentIdx + forwardOffset);

	unsigned int vertexOffset = 0;

	for (int i = start; i <= end; i++) {
		nodes.clear();

		const PlacedSegment& currentSegment = placedSegments.at(i);

		const std::vector<TrackNode>& currentNodes = currentSegment.segment->getNodes();
		for (int j = 0; j < currentNodes.size(); j++) {
			nodes.push_back(currentSegment.nodeToWorld(currentNodes[j]));
		}

		TrackMesh mesh(nodes, *currentSegment.profile);

		mesh_vertex_data.reserve(mesh.getVertices().size() * 13);
		for (const TrackVertex& v : mesh.getVertices()) {
			mesh_vertex_data.insert(mesh_vertex_data.end(), {
				v.position.x, v.position.y, v.position.z,
				1.0f, 1.0f, 1.0f,
				v.uv.x, v.uv.y,
				v.normal.x, v.normal.y, v.normal.z,
				v.trackCoordinates.x, v.trackCoordinates.y
			});
		}

		mesh_index_data.reserve(mesh.getIndices().size());
		for (const unsigned int& idx : mesh.getIndices()) {
			mesh_index_data.insert(mesh_index_data.end(), idx + vertexOffset);
		}

		vertexOffset += mesh.getVertices().size();
	}
	
	return std::make_tuple(std::move(mesh_vertex_data), std::move(mesh_index_data));
}

void Track::append(std::shared_ptr<const TrackSegment> segment, std::shared_ptr<const TrackProfile> profile) {
	glm::mat4 toWorld;
	float distanceFromStart;

	if (placedSegments.empty()) {
		const TrackNode& in = segment->getNodes().front();

		glm::mat3 outBase = glm::mat3(glm::vec3(0, 0, -1), glm::vec3(0, 1, 0), glm::vec3(1, 0, 0));
		glm::mat3 inBase = glm::mat3(in.forward, in.tiltedUp, in.right);
		glm::mat3 rotation = outBase * glm::transpose(inBase);
		
		glm::vec3 translation = - (rotation * in.position);
		toWorld = glm::translate(glm::mat4(1.0f), translation) * glm::mat4(rotation);
		distanceFromStart = 0.0f;
	} else {
		const PlacedSegment& prev = placedSegments.back();
		const TrackNode& out = prev.segment->getNodes().back();
		const TrackNode& in = segment->getNodes().front();

		/* Implement of base change described here: https://math.stackexchange.com/questions/3690075/computing-a-3d-rotation-matrix-aligning-1-orthonormal-basis-to-another */

		glm::mat3 outBase = glm::mat3(prev.toWorld) * glm::mat3(out.forward, out.tiltedUp, out.right);
		glm::mat3 inBase = glm::mat3(in.forward, in.tiltedUp, in.right);
		glm::mat3 rotation = outBase * glm::transpose(inBase);

		/* Calculate translation as difference between the position of the last point of the previous TrackSegment and the position of the first point of new TrackSegment rotated by the calculated amount */
		glm::vec3 worldOutPosition = prev.toWorld * glm::vec4(out.position, 1.0f);
		glm::vec3 translation = worldOutPosition - (rotation * in.position);

		/* Compute transformation matrix */
		toWorld = glm::translate(glm::mat4(1.0f), translation) * glm::mat4(rotation);
		distanceFromStart = prev.distanceFromStart + prev.segment->getNodes().back().distance;
	}

	PlacedSegment newSegment{};

	newSegment.id = nextId++;
	newSegment.segment = segment;
	newSegment.profile = profile;
	newSegment.toWorld = toWorld;
	newSegment.toLocal = inverse(toWorld);
	newSegment.distanceFromStart = distanceFromStart;

	placedSegments.push_back(newSegment);
}

bool Track::updateTrack(
	unsigned int previousSegment,
	unsigned int currentSegment,
	const std::shared_ptr<const TrackSegment>& nextSegment,
	const std::shared_ptr<const TrackProfile>& nextProfile
) {
	if (currentSegment + 1 >= placedSegments.size()) append(nextSegment, nextProfile);
	return currentSegment != previousSegment;
}

std::pair<glm::vec3, glm::quat> Track::respawn(TrackCursor& cursor, int penalty) const {
	int nodeId = cursor.node - penalty;
	int segmentId = cursor.segment;
	while (nodeId < 0 && segmentId > 0) {
		segmentId--;
		nodeId += placedSegments.at(segmentId).segment->getNodes().size();
	}
	nodeId = std::max(0, nodeId);

	const PlacedSegment& seg = placedSegments.at(segmentId);
	const std::vector<TrackNode>& nodes = seg.segment->getNodes();
	nodeId = std::min(nodeId, static_cast<int>(nodes.size()) - 2);

	/* Update cursor */
	cursor.segment = static_cast<unsigned int>(segmentId);
	cursor.node = static_cast<unsigned int>(nodeId);

	const TrackNode node = seg.nodeToWorld(nodes[nodeId]);

	auto profile = seg.profile;
	const ProfilePoint center = profile->pointAtU(profile->getWidth() * 0.5f);
	
	glm::vec3 position = 
		node.position +
		node.right * center.position.x +
		node.tiltedUp * center.position.y;

	glm::vec3 up = glm::normalize(
		node.right * center.normal.x +
		node.tiltedUp * center.normal.y
	);

	glm::quat orientation = glm::quatLookAt(glm::normalize(node.forward), up);

	return { position, orientation };
}

/**
 * Loads all *.txt files inside the `path` directory as TrackSegment objects for TrackGeneration.
 */
TrackGenerator TrackGenerator::fromDirectory(u32 seed, const std::string& segmentsPath, const std::string& profilesPath) {
	std::vector<std::shared_ptr<const TrackSegment>> segments;
	std::vector<std::shared_ptr<const TrackProfile>> profiles;

	for (const auto& entry : std::filesystem::directory_iterator(segmentsPath)) {
		if (entry.is_regular_file() && entry.path().extension() == ".txt") {
			segments.push_back(std::make_shared<const TrackSegment>(
				TrackSegment::fromFile(entry.path().string(), 32)
			));
		}
	}

	for (const auto& entry : std::filesystem::directory_iterator(profilesPath)) {
		if (entry.is_regular_file() && entry.path().extension() == ".txt") {
			profiles.push_back(std::make_shared<const TrackProfile>(
				TrackProfile::fromFile(entry.path().string(), 32)
			));
		}
	}

	return TrackGenerator(seed, segments, profiles);
}

std::pair<std::shared_ptr<const TrackSegment>,std::shared_ptr<const TrackProfile>> TrackGenerator::next() {
	std::uniform_int_distribution<size_t> segmentDistribution(0, segments.size() - 1);
	std::uniform_int_distribution<size_t> profileDistribution(0, profiles.size() - 1);

	return { 
		segments[segmentDistribution(gen)],
		profiles[profileDistribution(gen)]
	};
}

std::vector<TrackHole> Track::getHolesAroundCursor(const TrackCursor& cursor) const {
	std::vector<TrackHole> result;

	const int currentSegmentIdx = static_cast<int>(cursor.segment);
	const int forwardOffset = 1, backwardsOffset = 1;

	const int start = std::max(currentSegmentIdx - backwardsOffset, 0);
	const int end = std::min(static_cast<int>(placedSegments.size()) - 1, currentSegmentIdx + forwardOffset);

	for (int i = start; i <= end; i++) {
		const PlacedSegment& seg = placedSegments.at(i);
		for (const TrackHole& h : seg.holes) {
			result.push_back(h.toWorld(seg.distanceFromStart));
		}
	}

	return result;
}

void Track::addHoleObstacle(PlacedSegment& seg, const TrackHole& hole) {
	seg.holes.push_back(hole);
}

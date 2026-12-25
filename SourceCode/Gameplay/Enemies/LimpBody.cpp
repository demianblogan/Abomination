#include "Gameplay/Enemies/LimpBody.h"

#include "Core/Profiling/ProfileZone.h"
#include "Renderer/ModelPose.h"
#include "Renderer/ModelRenderer.h"
#include "Renderer/RenderSystem.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/mat3x3.hpp>
#include <glm/matrix.hpp>
#include <glm/trigonometric.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <utility>

namespace Abomination::Gameplay
{
    namespace
    {
        // The balls of a dog.
        enum DogPoint : std::size_t
        {
            HipLeft, HipRight, Rump, TailRoot,
            ShoulderLeft, ShoulderRight, Withers, Belly, NeckRoot,
            HeadBack, Nose,
            ElbowLeft, PawLeft, ElbowRight, PawRight,
            KneeLeft, HockLeft, ToeLeft, KneeRight, HockRight, ToeRight,
            TailMiddle, TailTip,
            Waist, SpineRear, SpineFront,
        };

        // The heavy ones are the body, the light ones the ends of the legs and the tail, which whip after it.
        constexpr std::array DogPoints{
            // The hips and the shoulders are small: wide ones are a stand the body lies on, on its back, its
            // paws up in the air.
            LimpPointShape{"L Thigh", {}, 0.02f, 3.0f},
            LimpPointShape{"R Thigh", {}, 0.02f, 3.0f},
            LimpPointShape{"Pelvis", {0.0f, 0.06f, 0.0f}, 0.06f, 2.0f},
            LimpPointShape{"Tail_", {}, 0.03f, 1.0f},
            LimpPointShape{"L UpperArm", {}, 0.015f, 3.0f},
            LimpPointShape{"R UpperArm", {}, 0.015f, 3.0f},
            LimpPointShape{"Spine1", {-0.02f, 0.1f, -0.06f}, 0.06f, 3.0f},
            LimpPointShape{"Spine1", {-0.02f, -0.06f, -0.1f}, 0.07f, 3.0f},
            LimpPointShape{"Neck", {}, 0.07f, 2.0f},
            LimpPointShape{"Head_", {}, 0.08f, 2.0f},
            LimpPointShape{"Head_", {0.0f, -0.05f, -0.16f}, 0.04f, 1.0f},
            LimpPointShape{"L Forearm", {}, 0.035f, 0.8f},
            LimpPointShape{"L Hand", {0.0f, 0.02f, 0.0f}, 0.03f, 0.5f},
            LimpPointShape{"R Forearm", {}, 0.035f, 0.8f},
            LimpPointShape{"R Hand", {0.0f, 0.02f, 0.0f}, 0.03f, 0.5f},
            LimpPointShape{"L Calf", {}, 0.045f, 1.0f},
            LimpPointShape{"L Foot", {}, 0.03f, 0.6f},
            LimpPointShape{"L Toe0_", {0.0f, 0.03f, 0.0f}, 0.03f, 0.4f},
            LimpPointShape{"R Calf", {}, 0.045f, 1.0f},
            LimpPointShape{"R Foot", {}, 0.03f, 0.6f},
            LimpPointShape{"R Toe0_", {0.0f, 0.03f, 0.0f}, 0.03f, 0.4f},
            LimpPointShape{"Tail1", {}, 0.02f, 0.3f},
            LimpPointShape{"Tail2", {0.0f, 0.0f, 0.08f}, 0.015f, 0.2f},
            LimpPointShape{"Spine1", {}, 0.09f, 2.0f},
            LimpPointShape{"Spine1", {0.0f, 0.14f, 0.04f}, 0.02f, 1.0f},
            LimpPointShape{"Spine1", {0.0f, 0.14f, -0.04f}, 0.02f, 1.0f},
        };

        // The waist belongs to both: the joint they turn around.
        constexpr std::array<std::size_t, 6> DogHindquarters{HipLeft, HipRight, Rump, TailRoot, Waist, SpineRear};
        constexpr std::array<std::size_t, 7> DogChest{ShoulderLeft, ShoulderRight, Withers, Belly, NeckRoot, Waist, SpineFront};
        constexpr std::array<std::span<const std::size_t>, 2> DogSolids{DogHindquarters, DogChest};

        constexpr std::array DogSticks{
            // The twist of the small of the back: two balls side by side over the waist, one of each half; about 40 degrees
            // take them as far apart as they may be.
            LimpStickShape{SpineRear, SpineFront, 0.3f, 1.6f},
            // The bones.
            LimpStickShape{NeckRoot, HeadBack},
            LimpStickShape{HeadBack, Nose},
            LimpStickShape{ShoulderLeft, ElbowLeft},
            LimpStickShape{ElbowLeft, PawLeft},
            LimpStickShape{ShoulderRight, ElbowRight},
            LimpStickShape{ElbowRight, PawRight},
            LimpStickShape{HipLeft, KneeLeft},
            LimpStickShape{KneeLeft, HockLeft},
            LimpStickShape{HockLeft, ToeLeft},
            LimpStickShape{HipRight, KneeRight},
            LimpStickShape{KneeRight, HockRight},
            LimpStickShape{HockRight, ToeRight},
            LimpStickShape{TailRoot, TailMiddle},
            LimpStickShape{TailMiddle, TailTip},
        };

        constexpr std::array<std::string_view, 2> DogRearJoints{"Pelvis", "Spine_"};
        constexpr std::array<std::string_view, 3> DogChestJoints{"Spine1", "L Clavicle", "R Clavicle"};
        constexpr std::array<std::string_view, 1> DogNeckJoints{"Neck"};
        constexpr std::array<std::string_view, 1> DogHeadJoints{"Head_"};
        constexpr std::array<std::string_view, 1> DogUpperArmLeft{"L UpperArm"};
        constexpr std::array<std::string_view, 1> DogForearmLeft{"L Forearm"};
        constexpr std::array<std::string_view, 1> DogUpperArmRight{"R UpperArm"};
        constexpr std::array<std::string_view, 1> DogForearmRight{"R Forearm"};
        constexpr std::array<std::string_view, 1> DogThighLeft{"L Thigh"};
        constexpr std::array<std::string_view, 1> DogCalfLeft{"L Calf"};
        constexpr std::array<std::string_view, 1> DogFootLeft{"L Foot"};
        constexpr std::array<std::string_view, 1> DogThighRight{"R Thigh"};
        constexpr std::array<std::string_view, 1> DogCalfRight{"R Calf"};
        constexpr std::array<std::string_view, 1> DogFootRight{"R Foot"};
        constexpr std::array<std::string_view, 1> DogTailJoints{"Tail_"};
        constexpr std::array<std::string_view, 1> DogTailEndJoints{"Tail1"};

        // The first piece takes the joints above all others too (the roots of the skeleton).
        constexpr std::array<std::size_t, 3> Thin{Physics::NoPoint, Physics::NoPoint, Physics::NoPoint};
        // How far they swing is about how far they do in the clips of the living dog; but the legs fall
        // farther inwards, or the upper ones of a dog that lies on its side would hang in the air.
        constexpr std::array DogPieces{
            LimpPieceShape{Waist, Rump, {HipLeft, HipRight, Rump}, 0, 0.0f, 0.0f, 0.0f, 0.0f, DogRearJoints},
            LimpPieceShape{Waist, NeckRoot, {ShoulderLeft, ShoulderRight, Withers}, 0, 25.0f, 18.0f, 16.0f, 16.0f,
                           DogChestJoints},
            LimpPieceShape{NeckRoot, HeadBack, Thin, 1, 30.0f, 15.0f, 32.0f, 32.0f, DogNeckJoints},
            LimpPieceShape{HeadBack, Nose, Thin, 2, 12.0f, 45.0f, 20.0f, 20.0f, DogHeadJoints},
            LimpPieceShape{ShoulderLeft, ElbowLeft, Thin, 1, 45.0f, 50.0f, 22.0f, 36.0f, DogUpperArmLeft},
            LimpPieceShape{ElbowLeft, PawLeft, Thin, 4, 0.0f, 95.0f, 10.0f, 20.0f, DogForearmLeft},
            LimpPieceShape{ShoulderRight, ElbowRight, Thin, 1, 45.0f, 50.0f, 36.0f, 22.0f, DogUpperArmRight},
            LimpPieceShape{ElbowRight, PawRight, Thin, 6, 0.0f, 95.0f, 20.0f, 10.0f, DogForearmRight},
            LimpPieceShape{HipLeft, KneeLeft, Thin, 0, 40.0f, 45.0f, 20.0f, 30.0f, DogThighLeft},
            LimpPieceShape{KneeLeft, HockLeft, Thin, 8, 90.0f, 5.0f, 10.0f, 15.0f, DogCalfLeft},
            LimpPieceShape{HockLeft, ToeLeft, Thin, 9, 0.0f, 90.0f, 10.0f, 15.0f, DogFootLeft},
            LimpPieceShape{HipRight, KneeRight, Thin, 0, 40.0f, 45.0f, 30.0f, 20.0f, DogThighRight},
            LimpPieceShape{KneeRight, HockRight, Thin, 11, 90.0f, 5.0f, 15.0f, 10.0f, DogCalfRight},
            LimpPieceShape{HockRight, ToeRight, Thin, 12, 0.0f, 90.0f, 15.0f, 10.0f, DogFootRight},
            LimpPieceShape{TailRoot, TailMiddle, Thin, 0, 40.0f, 40.0f, 35.0f, 35.0f, DogTailJoints},
            LimpPieceShape{TailMiddle, TailTip, Thin, 14, 30.0f, 30.0f, 30.0f, 30.0f, DogTailEndJoints},
        };

        // Around a ball, this much farther still counts as the body for a shot (meters): the flesh between the balls.
        constexpr double FleshAround = 0.06;

        std::optional<std::size_t> FindJoint(const Renderer::SkeletonData& skeleton, std::string_view name)
        {
            for (std::size_t index = 0; index < skeleton.joints.size(); ++index)
                if (skeleton.joints[index].name.find(name) != std::string::npos)
                    return index;
            return std::nullopt;
        }

    }

    const LimpShape& GetDogLimpShape()
    {
        static constexpr LimpShape Shape{
            .points = DogPoints, .solids = DogSolids, .sticks = DogSticks, .pieces = DogPieces};
        return Shape;
    }

    std::optional<LimpBody> CreateLimpBody(const LimpShape& shape, const Renderer::SkeletonData& skeleton,
                                           std::span<const glm::mat4> jointMatrices, const glm::mat4& modelToWorld,
                                           const glm::vec3& velocity)
    {
        if (jointMatrices.size() != skeleton.joints.size())
            return std::nullopt;

        LimpBody body;
        const float scale = glm::length(glm::vec3(modelToWorld[0]));

        // Every ball where its joint is now, and where it is in the standing model, which the lengths are taken from: the
        // inverse bind matrix of a joint leads from the model as it was made into the joint.
        std::vector<glm::vec3> standing;
        for (const LimpPointShape& point : shape.points)
        {
            const std::optional<std::size_t> joint = FindJoint(skeleton, point.joint);
            if (!joint.has_value())
                return std::nullopt;
            const glm::mat4& toJoint = skeleton.joints[*joint].inverseBindMatrix;
            standing.push_back(glm::vec3(glm::inverse(toJoint)[3]) + point.offset);
            const glm::vec3 position(modelToWorld * jointMatrices[*joint] * toJoint * glm::vec4(standing.back(), 1.0f));
            body.ragdoll.points.push_back({.position = position,
                                           .positionBefore = position,
                                           .velocity = velocity,
                                           .radius = point.radius * scale,
                                           .mass = point.mass});
        }

        const auto addStick = [&](const LimpStickShape& stick)
        {
            const float length = glm::distance(standing[stick.first], standing[stick.second]) * scale;
            body.ragdoll.sticks.push_back({.first = stick.first,
                                           .second = stick.second,
                                           .shortest = length * stick.shortest,
                                           .longest = length * stick.longest});
        };
        // The limits first: the bones, gone through last, win.
        for (const LimpStickShape& stick : shape.sticks)
            addStick(stick);
        for (const std::span<const std::size_t> solid : shape.solids)
            for (std::size_t first = 0; first < solid.size(); ++first)
                for (std::size_t second = first + 1; second < solid.size(); ++second)
                    addStick({solid[first], solid[second], 1.0f, 1.0f});
        std::ranges::stable_partition(body.ragdoll.sticks, [](const Physics::RagdollStick& stick)
        { return stick.shortest < stick.longest; });
        // The pieces: how each lies in the standing model, and which balls hang on it.
        for (std::size_t index = 0; index < shape.pieces.size(); ++index)
        {
            const LimpPieceShape& pieceShape = shape.pieces[index];
            Physics::RagdollPiece piece{.first = pieceShape.first,
                                        .second = pieceShape.second,
                                        .frame = pieceShape.frame,
                                        .parent = pieceShape.parent,
                                        .forward = glm::radians(pieceShape.forward),
                                        .backward = glm::radians(pieceShape.backward),
                                        .left = glm::radians(pieceShape.left),
                                        .right = glm::radians(pieceShape.right)};
            if (pieceShape.frame[0] != Physics::NoPoint)
                piece.standingFrame = Physics::CalculatePieceFrame(
                    standing[pieceShape.frame[0]], standing[pieceShape.frame[1]], standing[pieceShape.frame[2]]);

            // To the right of the body, at right angles to the bone; and, at right angles to both, forwards for a bone that
            // hangs down (up for one that points forwards).
            piece.bone = glm::normalize(standing[piece.second] - standing[piece.first]);
            piece.sideAxis = glm::normalize(Core::LocalRight - piece.bone * glm::dot(Core::LocalRight, piece.bone));
            piece.forwardAxis = glm::cross(piece.sideAxis, piece.bone);

            // Its own balls (a wide piece: its solid), without the joint it turns around, for that stays; every piece before
            // it that it hangs on gets them too.
            std::vector<std::size_t> own{piece.first, piece.second};
            if (index < shape.solids.size())
                own.assign(shape.solids[index].begin(), shape.solids[index].end());
            const auto addTo = [](std::vector<std::size_t>& list, std::span<const std::size_t> points, std::size_t pivot)
            {
                for (const std::size_t point : points)
                    if (point != pivot && std::ranges::find(list, point) == list.end())
                        list.push_back(point);
            };
            if (index > 0)
            {
                const LimpPieceShape& parent = shape.pieces[pieceShape.parent];
                std::vector<std::size_t> parentOwn{parent.first, parent.second};
                if (pieceShape.parent < shape.solids.size())
                    parentOwn.assign(shape.solids[pieceShape.parent].begin(), shape.solids[pieceShape.parent].end());
                addTo(piece.parentPoints, parentOwn, piece.first);
            }
            addTo(piece.points, own, piece.first);
            for (std::size_t below = index; below > 0; below = shape.pieces[below].parent)
            {
                Physics::RagdollPiece& above = body.ragdoll.pieces[shape.pieces[below].parent];
                addTo(above.points, piece.points, above.first);
            }
            body.ragdoll.pieces.push_back(std::move(piece));
        }

        // A living dog on the run swings some legs a little farther than the limits. They are widened to that, or the legs
        // would jump back in the moment it dies.
        for (std::size_t index = 1; index < body.ragdoll.pieces.size(); ++index)
        {
            const glm::vec2 swing = Physics::MeasurePieceSwing(body.ragdoll, index);
            Physics::RagdollPiece& piece = body.ragdoll.pieces[index];
            piece.forward = std::max(piece.forward, swing.x);
            piece.backward = std::max(piece.backward, -swing.x);
            piece.left = std::max(piece.left, -swing.y);
            piece.right = std::max(piece.right, swing.y);
        }

        std::vector<glm::vec3> positions;
        for (const Physics::RagdollPoint& point : body.ragdoll.points)
            positions.push_back(point.position);
        body.turnsAtDeath = Physics::CalculatePieceTurns(body.ragdoll, positions);
        for (const Physics::RagdollPiece& piece : body.ragdoll.pieces)
            body.placesAtDeath.push_back(positions[piece.first]);

        // The joints: parents come before their children, so a joint without a piece finds that of its parent known.
        for (std::size_t index = 0; index < skeleton.joints.size(); ++index)
        {
            const Renderer::SkeletonJoint& joint = skeleton.joints[index];
            std::size_t owner = joint.parent.has_value() ? body.jointPieces[*joint.parent] : 0;
            for (std::size_t piece = 0; piece < shape.pieces.size(); ++piece)
                for (const std::string_view name : shape.pieces[piece].joints)
                    if (joint.name.find(name) != std::string::npos)
                        owner = piece;
            body.jointPieces.push_back(owner);
            body.jointsAtDeath.push_back(modelToWorld * jointMatrices[index]);
        }
        return body;
    }

    void CalculateLimpJoints(const LimpBody& body, float interpolationFactor, std::vector<glm::mat4>& joints)
    {
        std::vector<glm::vec3> positions;
        for (const Physics::RagdollPoint& point : body.ragdoll.points)
            positions.push_back(glm::mix(point.positionBefore, point.position, interpolationFactor));

        // How every piece has turned and moved since the death (the inverse of a turn is its transpose).
        const std::vector<glm::mat3> turns = Physics::CalculatePieceTurns(body.ragdoll, positions);
        std::vector<glm::mat4> moves;
        for (std::size_t piece = 0; piece < turns.size(); ++piece)
            moves.push_back(glm::translate(glm::mat4(1.0f), positions[body.ragdoll.pieces[piece].first]) *
                            glm::mat4(turns[piece] * glm::transpose(body.turnsAtDeath[piece])) *
                            glm::translate(glm::mat4(1.0f), -body.placesAtDeath[piece]));

        joints.clear();
        for (std::size_t index = 0; index < body.jointsAtDeath.size(); ++index)
            joints.push_back(moves[body.jointPieces[index]] * body.jointsAtDeath[index]);
    }

    std::vector<Core::Transform> FindLimpPieces(const LimpBody& body)
    {
        std::vector<glm::vec3> positions;
        for (const Physics::RagdollPoint& point : body.ragdoll.points)
            positions.push_back(point.position);
        const std::vector<glm::mat3> turns = Physics::CalculatePieceTurns(body.ragdoll, positions);

        std::vector<Core::Transform> pieces;
        for (std::size_t index = 0; index < turns.size(); ++index)
        {
            const Physics::RagdollPiece& piece = body.ragdoll.pieces[index];
            pieces.push_back({.position = (positions[piece.first] + positions[piece.second]) * 0.5f,
                              .rotation = glm::normalize(glm::quat_cast(turns[index]))});
        }
        return pieces;
    }

    std::optional<double> IntersectLimpBody(const LimpBody& body, const glm::dvec3& origin, const glm::dvec3& direction,
                                            double maximumDistance)
    {
        std::optional<double> nearest;
        for (const Physics::RagdollPoint& point : body.ragdoll.points)
        {
            // The point of the ray nearest to the middle of the ball, and half the way of the ray inside the ball.
            const glm::dvec3 toBall = glm::dvec3(point.position) - origin;
            const double along = glm::dot(toBall, direction);
            const double radius = static_cast<double>(point.radius) + FleshAround;
            const double inside = radius * radius - (glm::dot(toBall, toBall) - along * along);
            if (inside < 0.0 || along < 0.0)
                continue;
            const double distance = std::max(along - std::sqrt(inside), 0.0);
            if (distance < nearest.value_or(maximumDistance))
                nearest = distance;
        }
        return nearest;
    }

    void PoseLimpBodies(entt::registry& registry, const Renderer::ModelStore& models, float interpolationFactor)
    {
        PROFILE_ZONE();

        for (const auto [entity, body, modelRenderer] : registry.view<const LimpBody, const Renderer::ModelRenderer>().each())
        {
            // The render system places the model by the transform of the entity again: taken out here.
            const Core::Transform drawn = Renderer::CalculateEntityDrawnTransform(registry, entity, interpolationFactor);
            const glm::mat4 worldToModel =
                glm::inverse(Core::CalculateModelMatrix(drawn) * models.Get(modelRenderer.model).skeletonTransform);
            Renderer::ModelPose& pose = registry.get_or_emplace<Renderer::ModelPose>(entity);
            CalculateLimpJoints(body, interpolationFactor, pose.jointMatrices);
            for (glm::mat4& joint : pose.jointMatrices)
                joint = worldToModel * joint;
        }
    }
}

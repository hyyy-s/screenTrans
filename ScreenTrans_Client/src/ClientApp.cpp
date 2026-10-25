// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Yuan Aowei
#define _CRT_SECURE_NO_WARNINGS
#include <ClientApp.hpp>
#include "ui.hpp"

#ifndef NDEBUG
#	include <filesystem>
#endif//NDEBUG

#ifdef NDEBUG
	extern "C" {
#	include <libavutil/log.h>
	}
#endif//NDEBUG

#include <inttypes.h>
#include <cstdlib>

#include <atomic_imgui.hpp>

#ifdef _WIN32
#	include <timeapi.h>
#	pragma comment(lib, "winmm.lib")
#endif


#if defined(_WIN32)
#   define FONT_CJK_PATH "C:/Windows/Fonts/msyh.ttc"          // 微软雅黑
#elif defined(__APPLE__)
#   define FONT_CJK_PATH "/System/Library/Fonts/PingFang.ttc" // 苹方
#elif defined(__linux__)
#   define FONT_CJK_PATH "/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc"
#else
	static_assert(false, "unsupported platform font");
#endif

template <typename CB>
[[nodiscard]] std::size_t cbPop(CB& cb, typename CB::pointer out, std::size_t count) {
    using T = typename CB::value_type;
    if (count == 0 || cb.empty()) return 0;
    const std::size_t got = std::min<std::size_t>(count, cb.size());

    if constexpr (std::is_trivially_copyable_v<T>) {
        // 按字节复制，最快
        auto a1 = cb.array_one();
        auto a2 = cb.array_two();
        const std::size_t n1 = std::min(got, a1.second);
        std::memcpy(out, a1.first, n1 * sizeof(T));
        if (n1 < got) {
            std::memcpy(out + n1, a2.first, (got - n1) * sizeof(T));
        }
    }
    else if constexpr (std::is_copy_assignable_v<T>) {
        // 非平凡但可赋值：std::copy_n 会调 operator=
        std::copy_n(cb.begin(), got, out);
    }
    else {
		assert(false);
	}

    cb.erase_begin(got);
    return got;
}

#if USE_IMGUI
namespace ImGui {
	void PushU64(uint64_t id) {
		ImGui::PushID(static_cast<int>( id & 0xFFFFFFFFu));
		ImGui::PushID(static_cast<int>((id >> 32) & 0xFFFFFFFFu));
	}

	void PopU64() {
		ImGui::PopID();
		ImGui::PopID();
	}

	struct PushU64Guard {
		PushU64Guard(uint64_t id) { PushU64(id); }
		~PushU64Guard() { PopU64(); }
	};

	struct PushIdGuard {
		PushIdGuard(int id) { ImGui::PushID(id); }
		~PushIdGuard() { ImGui::PopID(); }
	};
}
#endif

std::unique_ptr<gl::Window> ClientApp::makeWindow() {
	glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
	glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
	glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
	auto res = std::make_unique<gl::Window>(1200, 720, glm::ivec2{ 200, 100 }, "FlexMeet-client");
	glfwMakeContextCurrent(res->m_get);
	GLASSERTK(gladLoadGLLoader((GLADloadproc)glfwGetProcAddress));
	glEnable(GL_BLEND);
	glEnable(GL_DEPTH_TEST);
	glDepthFunc(GL_LEQUAL);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
	return res;
}

void ClientApp::EnableCamera(bool enable) {
	if (enable) {
		if(!m_cameraCapture.IsOpened()) {
			bool ret;
			{
				std::lock_guard lock(mtx_camera);
				ret = m_cameraCapture.Open();
			}
			if (ret) [[likely]] {
				set(ui.send.share_camera, true);
				std::cout << "摄像头开启成功" << std::endl;
			}
			else {
				set(ui.send.share_camera, false);
				std::cout << "摄像头开启失败" << std::endl;
			}
			ST::DecodedFrame dummy;
			while (total_capture_frames.pop(dummy)) {}
			while (send_camera_packets.pop(dummy.rgba)) {}
			while (total_camera_frames.pop(dummy)) {}
		}
	}
	else {
		if(m_cameraCapture.IsOpened()) {
			m_cameraCapture.Close();
		}
		set(ui.send.share_camera, false);
	}
}

void ClientApp::CameraCaptureThread() {
	DEFER{
		[this]() {p_show.wait_threads.release(); }
	};

	std::vector<uint8_t> camBuf;
	int camW = 0, camH = 0;

	auto last_time = std::chrono::steady_clock::now();
	const double fps = 30.0;

	while (!p_show.ended() && !clientClosed()) {
		auto target_interval = std::chrono::duration_cast<std::chrono::steady_clock::duration>(
			std::chrono::duration<boost::float64_t>(1.0 / fps)
		);
		auto next_frame = last_time + target_interval;
		std::this_thread::sleep_until(next_frame);
		last_time = next_frame;

		
		bool wantCamera = get(ui.send.share_camera);
		
		if (wantCamera && !m_cameraCapture.IsOpened()) {
			EnableCamera(true);
		}
		
		if (!wantCamera && m_cameraCapture.IsOpened()) {
			EnableCamera(false);
		}

		if (!wantCamera) {
			continue;
		}

		bool camHasFrame = m_cameraCapture.GetFrame(camBuf, camW, camH);

		if (camHasFrame)
		{
			ST::DecodedFrame frame;
			frame.width = camW;
			frame.height = camH;
			frame.rgba.swap(camBuf);
			total_capture_frames.push(std::move(frame));
		}
	}

}
//发送转码
void ClientApp::CameraCaptureEncode() {
	DEFER{
		[this]() {p_show.wait_threads.release(); }
	};
	ST::DecodedFrame frame;
	while (!p_show.ended() && !clientClosed()) {
		if (total_capture_frames.pop(frame)) break;
		std::this_thread::sleep_for(std::chrono::milliseconds(10));
	}
	if (p_show.ended() || clientClosed()) return;

	int w = frame.width & ~1;
	int h = frame.height & ~1;

	ST::H264Encoder encoder(w, h, get(ui.video.encode.fps), get(ui.video.encode.bitrate));
	auto last_time = std::chrono::steady_clock::now();

	while (!p_show.ended() && !clientClosed()){
		if (!get(ui.send.share_camera)){
			std::this_thread::sleep_for(20ms);
			continue;
		}

		if (!total_capture_frames.pop(frame)){
			continue;
		}

		auto target_interval = std::chrono::duration_cast<std::chrono::steady_clock::duration>(
			std::chrono::duration<boost::float64_t>(1.0 / get(ui.send.fps))
		);
		auto next_frame = last_time + target_interval;
		std::this_thread::sleep_until(next_frame);
		last_time = next_frame;

		auto pkts = encoder.EncodeFrame(frame.rgba);
        

        if (!pkts.empty()) {
            //printf("[Encode] done, packets=%zu\n", pkts.size());
            
            for (auto& pkt : pkts) {
				if (!send_camera_packets.push(std::move(pkt))) {
					break;
				}
            }
        }
	}
}

void ClientApp::CameraDecode() {
	DEFER{ [this]() {
		p_show.wait_threads.release();
	} };
	H264Decoder decoder;
	std::vector<std::vector<uint8_t>> pkts(recv_camera_packets_count);
	while (!p_show.ended() && !clientClosed()) {
		const size_t pkts_count = recv_camera_packets.pop(pkts.data(), recv_camera_packets_count);
		if (pkts_count == 0) {
			std::this_thread::sleep_for(std::chrono::microseconds(500));
			continue;
		}
		for (size_t i = 0; i < pkts_count; ++i) {
			auto frames = decoder.DecodePacket(pkts[i]);
			for (auto& frame : frames) {
				total_camera_frames.push(std::move(frame));
			}
		}
	}
}

void ClientApp::storeUiState() {
	std::FILE* const file = std::fopen("FlexMeet.ini", "wb");
	DEFER([file]() { std::fclose(file); });
	assert(file);
	Ui buf_ui;

	constexpr size_t BEGIN = __LINE__ + 1; // === BEGIN - 1 ===
	memcpy(buf_ui.p1.ipv4, p1.ipv4, sizeof(p1.ipv4));//
	buf_ui.p1.port = net::host_to_network(p1.port);
	memcpy(buf_ui.p1.name, p1.name, sizeof(p1.ipv4));
	buf_ui.p2.passwd = net::host_to_network(p2.passwd);//
	buf_ui.p3.room_id = net::host_to_network(p3.room_id);//
	buf_ui.p3.passwd = net::host_to_network(p3.passwd);//
	buf_ui.send.fps = net::host_to_network(get(ui.send.fps));//
	buf_ui.send.share_audio = net::host_to_network(get(ui.send.share_audio));
	buf_ui.send.share_video = net::host_to_network(get(ui.send.share_video));
	buf_ui.send.share_camera = net::host_to_network(get(ui.send.share_camera));
	buf_ui.video.fps = net::host_to_network(get(ui.video.fps));//
	buf_ui.video.encode.fps = net::host_to_network(get(ui.video.encode.fps));
	buf_ui.video.encode.bitrate = net::host_to_network(get(ui.video.encode.bitrate));
	buf_ui.video.encode.width = net::host_to_network(get(ui.video.encode.width));
	buf_ui.video.encode.height = net::host_to_network(get(ui.video.encode.height));
	buf_ui.room_user.host.set_room_passwd = net::host_to_network(get(ui.room_user.host.set_room_passwd));
	buf_ui.room_user.host.mute_all_keep = net::host_to_network(get(ui.room_user.host.mute_all_keep));
	constexpr size_t END = __LINE__; // === END ===
	static_assert(END - BEGIN == count_basic_members<Ui>());

	std::fwrite(&buf_ui, sizeof(buf_ui), 1, file);
}

void ClientApp::loadUiState() {
	std::FILE* const file = std::fopen("FlexMeet.ini", "rb");
	DEFER([file]() { if (file) { std::fclose(file); }});
	if (!file) { return; }
	std::fseek(file, 0, SEEK_END);
	const auto file_size = std::ftell(file);
	if (file_size != sizeof(Ui)) { return; }
	std::rewind(file);
	Ui buf_ui;
	fread(&buf_ui, sizeof(Ui), 1, file);
	constexpr size_t BEGIN = __LINE__ + 1; // === BEGIN -1 ===
	memcpy( p1.ipv4,							buf_ui.p1.ipv4, sizeof(p1.ipv4));//
			p1.port	=							net::network_to_host(buf_ui.p1.port);
	memcpy( p1.name,							buf_ui.p1.name, sizeof(p1.ipv4));
			p2.passwd =							net::network_to_host(buf_ui.p2.passwd);//
			p3.room_id =						net::network_to_host(buf_ui.p3.room_id);//
			p3.passwd =							net::network_to_host(buf_ui.p3.passwd);//
	set(	ui.send.fps,						net::network_to_host(buf_ui.send.fps));//
	set(	ui.send.share_audio,				net::network_to_host(buf_ui.send.share_audio));
	set(	ui.send.share_video,				net::network_to_host(buf_ui.send.share_video));
	set(	ui.send.share_camera,				net::network_to_host(buf_ui.send.share_camera));
	set(	ui.video.fps,						net::network_to_host(buf_ui.video.fps));//
	set(	ui.video.encode.fps,				net::network_to_host(buf_ui.video.encode.fps));
	set(	ui.video.encode.bitrate,			net::network_to_host(buf_ui.video.encode.bitrate));
	set(	ui.video.encode.width,				net::network_to_host(buf_ui.video.encode.width));
	set(	ui.video.encode.height,				net::network_to_host(buf_ui.video.encode.height));
	set(	ui.room_user.host.set_room_passwd,	net::network_to_host(buf_ui.room_user.host.set_room_passwd));
	set(	ui.room_user.host.mute_all_keep,	net::network_to_host(buf_ui.room_user.host.mute_all_keep));
	constexpr size_t END = __LINE__; // === END ===
	static_assert(END - BEGIN == count_basic_members<Ui>());
}

template<bool lock_users>
bool ClientApp::isHost() {
	if constexpr (lock_users) {
		std::lock_guard lock(mtx_users);
		return get(users[get(logger.id)].is_host);
	}
	else {
		return get(users[get(logger.id)].is_host);
	}
}

bool ClientApp::clientClosed() {
	std::lock_guard lock(mtx_close);
	return client.Closed();
}

void ClientApp::Receive() {
	DEFER{ [this]() {
		p_show.wait_threads.release();
	}};

	struct {
		Signal signals{};
		user::id_t id{ user::invalid_id };
		std::string other_name{};
		bool is_host_from_server{};
		uint32_t room_passwd{};
		bool is_host_from_client{};
		user::id_t wanna_kick_off{};
		//bool mute_all_once{};
		//bool mute_all_keep{};
		//bool share_audio{};
		//std::vector<float> audioFrames{};
		bool has_words_msg{};
		user::id_t words_msg_target{};
		char words_msg[words_msg_bytes];
		bool share_video{};
		int32_t pk_size{};
		std::vector<uint8_t> pk{};

		bool share_camera{};
		int32_t cam_pk_size{};
		std::vector<uint8_t> cam_pk{};

		void restore() {
		}
	} rv;

	while (!p_show.ended() && !clientClosed()) {
		rv.restore();
		bool recv_ok{true};
		if (!client.ReceiveBy(rv.signals) ||  
			!client.ReceiveBy(rv.id)) [[unlikely]] 
		{
			break;
		}
		if (rv.signals & signal_closed) [[unlikely]] {
			{
				std::lock_guard lock(mtx_users);
				auto count = std::erase_if(users, [&](auto& user) { return user.first == rv.id;});
			}
			set(ui.room_user.chosen_user, get(logger.id));
			continue;
		}

		client.ReceiveBy(rv.other_name);
		if (!client.ReceiveBy(rv.is_host_from_server)) [[unlikely]] { break; }
		if (rv.is_host_from_server && get(logger.id) == rv.id) {
			if (!client.ReceiveBy(rv.room_passwd)) [[unlikely]] { break; }
			set(ui.room_user.host.room_passwd, rv.room_passwd);
		}
		if (!client.ReceiveBy(rv.is_host_from_client)) [[unlikely]] { break; }
		if (rv.is_host_from_client) {
			client.ReceiveBy(rv.wanna_kick_off);
			//client.ReceiveBy(rv.mute_all_once);
			//client.ReceiveBy(rv.mute_all_keep);
		}
		//if (!client.ReceiveBy(rv.share_audio)) [[unlikely]] { break; }
		//if (rv.share_audio) {
			//client.ReceiveBy(rv.audioFrames);
		//}
		//else {
			//rv.audioFrames.resize(0);
		//}

		if (!client.ReceiveBy(rv.has_words_msg)) [[unlikely]] { break; }
		if (rv.has_words_msg) [[unlikely]] {
			client.ReceiveBy(rv.words_msg_target);
			if (rv.words_msg_target == user::public_target) {
				client.ReceiveBy(rv.words_msg, sizeof(rv.words_msg));
				{
					std::lock_guard lock0(mtx_users);
					std::lock_guard lock1(ui.send.total_words_msg.mtx);
					ui.send.total_words_msg.buf.push_back(users[rv.id].name + ": " + rv.words_msg);
				}
			}
			else if (rv.words_msg_target == logger.id) {
				client.ReceiveBy(rv.words_msg, sizeof(rv.words_msg));
				{
					std::lock_guard lock(mtx_users);
					users[rv.id].total_words_msg.buf.push_back(users[rv.id].name + ": " + rv.words_msg);
				}
			}
		}

		if (!client.ReceiveBy(rv.share_video)) [[unlikely]] { break; }

		if (rv.is_host_from_client) {
			if (rv.wanna_kick_off == get(logger.id)) [[unlikely]] {
				p_show.setEnd(true, ShowPara::End::kickOff);
			}
			//if (rv.mute_all_once && rv.id != logger.id) [[unlikely]] {
			//	set(ui.send.share_audio, false);
			//}
			//if (rv.mute_all_keep && rv.id != logger.id) {
			//	set(ui.send.share_audio, false);
			//	set(ui.room_user.is_muted_keep, true);
			//}
			//else {
			//	set(ui.room_user.is_muted_keep, false);
			//}
		}
		{
			std::lock_guard lock(mtx_users);
			auto [itr, first] = users.try_emplace(rv.id);
			itr->second.name = rv.other_name;
			auto& user = itr->second;
			//user.audioBuf.push(rv.audioFrames.begin(), rv.audioFrames.end());
			//set(user.share_audio, rv.share_audio);
			set(user.is_host, rv.is_host_from_server);
			set(user.share_video, rv.share_video);
		}

		if (rv.signals & signal_choiceNotMatch) { continue; }

		// each packet
		if (rv.share_video) {
			if (!client.ReceiveBy(rv.pk_size)) [[unlikely]] { break; }
			const net::EndSrcTar endSrcTar{
				rv.signals & signal_littleEnd ? net::End::little : net::End::big, 
				net::End::native
			};
			for (int i = 0;i < rv.pk_size;++i) {
				if (!client.ReceiveBy(rv.pk, endSrcTar)) [[unlikely]] { break; }
				recv_screen_packets.push(std::move(rv.pk));
			}
		}

		if (!client.ReceiveBy(rv.share_camera)) [[unlikely]] { break; }
		{
			std::lock_guard lock(mtx_users);
			set(users[rv.id].share_camera, rv.share_camera);
		}
		if (rv.share_camera)
		{
			if (!client.ReceiveBy(rv.cam_pk_size)) [[unlikely]] { break; }
			const net::EndSrcTar endSrcTar{
				rv.signals & signal_littleEnd ? net::End::little : net::End::big,
				net::End::native
			};
			for (int i = 0; i < rv.cam_pk_size; i++)
			{
				if (!client.ReceiveBy(rv.cam_pk, endSrcTar)) [[unlikely]] { break; }
				recv_camera_packets.push(std::move(rv.cam_pk));
			}
		}
	}
}

void ClientApp::Send() {
	DEFER{
		[this]() {p_show.wait_threads.release();}
	};

	auto last_time = std::chrono::steady_clock::now();
	util::Timer timer;
	timer.restart();
	double sum_time{};
	while(!p_show.ended() && !clientClosed()){
		const auto target_interval = std::chrono::duration_cast<std::chrono::steady_clock::duration>(
			std::chrono::duration<boost::float64_t>(1.0 / get(ui.send.fps))
		);
		auto next_frame = last_time + target_interval;
		std::this_thread::sleep_until(next_frame);
		last_time = next_frame;

		{
			const double sec = timer.seconds();
			sum_time += sec;
			if (sum_time > 0.4) {
				set(ui.send.real_fps, 1 / sec);
				sum_time = 0;
			}
		}

		timer.restart();

		bool share_video = get(ui.send.share_video);

		std::vector<std::vector<uint8_t>> packets(send_screen_packets_count);
		int32_t pk_size = static_cast<int32_t>(send_screen_packets.pop(packets.data(), send_screen_packets_count));

		bool is_host_from_client = isHost<true>();
		assert(get(logger.id) != user::invalid_id);
		client.Send(net::End::native == net::End::little);
		client.Send(get(logger.id));
		{
			std::lock_guard lock(logger.mtx_name);
			client.Send(logger.name);
		}
		client.Send(is_host_from_client);
		if (is_host_from_client) {
			client.Send(get(ui.room_user.host.set_room_passwd));
			set(ui.room_user.host.set_room_passwd, Room::invalid_passwd);
			client.Send(get(ui.room_user.host.wanna_kick_off));
			set(ui.room_user.host.wanna_kick_off, user::invalid_id);
			client.Send(get(ui.room_user.host.transfer_host));
			set(ui.room_user.host.transfer_host, user::invalid_id);
			//client.Send(get(ui.room_user.host.mute_all_once));
			//set(ui.room_user.host.mute_all_once, false);
			//client.Send(get(ui.room_user.host.mute_all_keep));
		}
		bool has_words_msg;
		{
			std::lock_guard lock(ui.send.words_msg.mtx);
			has_words_msg = ui.send.words_msg.buf[0] != '\0';
		}
		client.Send(has_words_msg);
		if (has_words_msg) [[unlikely]] {
			user::id_t target = get(ui.send.words_msg_target);
			client.Send(target);
			char buf[sizeof(ui.send.words_msg.buf)];
			{
				std::lock_guard lock(ui.send.words_msg.mtx);
				memcpy(buf, ui.send.words_msg.buf, sizeof(buf));
				ui.send.words_msg.buf[0] = '\0';
			}
			client.Send(buf, sizeof(buf));
			if (target != user::public_target) {
				std::lock_guard lock(mtx_users);
				auto& user = users[target];
				user.total_words_msg.buf.push_back(logger.name + ": " + buf);
			}
		}
		client.Send(get(ui.room_user.chosen_user));
		client.Send(share_video);
		if (share_video) {
			client.Send(pk_size);
			for (size_t i = 0;i < pk_size;++i) {
				auto& packet = packets[i];
				//client.Send(packet.data(), packet.size());
				client.Send(packet);
			}
		}

		bool share_camera = get(ui.send.share_camera);
		std::vector<std::vector<uint8_t>> cam_packets(send_camera_packets_count);
		int32_t cam_pk_size = static_cast<int32_t>(send_camera_packets.pop(cam_packets.data(), send_camera_packets_count));

		client.Send(share_camera);
		if (share_camera){
			client.Send(cam_pk_size);
			for (int32_t i = 0; i < cam_pk_size; i++){
				client.Send(cam_packets[i]);
			}
		}
	}
}

void ClientApp::audioSend(){
	DEFER{
		[this]() {p_show.wait_threads.release();}
	};
	audio::Capture ad_cpt{ audio::sampleRate, audio::channels, audio::periodSizeInFrames, audio::bufSec };
	ad_cpt.Start();
	std::vector<float> buf_audio{};
	std::vector<uint8_t> audio_compressed{};

	auto last_time = std::chrono::steady_clock::now();
	while (!p_show.ended() && !clientClosed()) {
		const auto target_interval = std::chrono::duration_cast<std::chrono::steady_clock::duration>(
			std::chrono::duration<boost::float64_t>(1.0 / (audio::sampleRate / audio::periodSizeInFrames))
		);
		auto next_frame = last_time + target_interval;
		std::this_thread::sleep_until(next_frame);
		last_time = next_frame;

		client_audio.Send(get(logger.id));
		faudio_t faudio{ 0 };
		if (net::End::native == net::End::little) { faudio |= faudio_little_end; }
		if (get(ui.send.share_audio)) { faudio |= faudio_share; }
		if (isHost<true>()) { faudio |= faudio_is_host; }
		if (get(ui.room_user.host.mute_all_once)) [[unlikely]] { faudio |= faudio_mute_all_once; }
		if (get(ui.room_user.host.mute_all_keep)) { faudio |= faudio_mute_all_keep; }
		set(ui.room_user.host.mute_all_once, false);

		client_audio.Send(faudio);
		if (faudio & faudio_share) {
			if (ui.room_user.is_muted_keep) {
				float tmp;
				client_audio.Send(&tmp, 0);
			}
			else {
				ad_cpt.giveFrames(buf_audio);
				audioCompressor.compress(audio_compressed, buf_audio);
				//client_audio.Send(buf_audio.data(), sizeof(buf_audio[0]) * buf_audio.size());
				client_audio.Send(audio_compressed.data(), sizeof(audio_compressed[0]) * audio_compressed.size());
			}
			//client_audio.Send(ui.room_user.is_muted_keep ? std::vector<float>{} : std::move(ad_cpt.giveFrames(buf_audio)));//move
		}
	}
}

void ClientApp::audioRecv(){
	DEFER{ [this]() {
		audioPlayer.stop();
		p_show.wait_threads.release();
	}};
	audioPlayer.start();
	

	struct {
		user::id_t id{};
		faudio_t faudio{};
		std::vector<float> audioFrames{};
		std::vector<uint8_t> audio_compressed{};
		void restore() {
		
		}
	} rv{};


	while (!p_show.ended() && !clientClosed()) {
		client_audio.ReceiveBy(rv.id);
		client_audio.ReceiveBy(rv.faudio);
		
		const net::EndSrcTar endSrcTar{
			rv.faudio & faudio_little_end ? net::End::little : net::End::big,
			net::End::native
		};

		if (rv.faudio & faudio_share) {
			bool ok = client_audio.ReceiveBy(rv.audio_compressed, endSrcTar);
			if (ok) [[likely]] {
				if (rv.audio_compressed.empty()) {
					rv.audioFrames.resize(0);
				}
				else {
					audioCompressor.decompress(rv.audioFrames, rv.audio_compressed);
				}
			}
		}
		else {
			rv.audioFrames.resize(0);
		}

		if (rv.faudio & faudio_is_host) {
			if ((rv.faudio & faudio_mute_all_once) && rv.id != logger.id) [[unlikely]] {
				set(ui.send.share_audio, false);
			}
			if ((rv.faudio & faudio_mute_all_keep) && rv.id != logger.id) {
				set(ui.send.share_audio, false);
				set(ui.room_user.is_muted_keep, true);
			}
			else {
				set(ui.room_user.is_muted_keep, false);
			}
		}
		{
			std::lock_guard lock(mtx_users);
			auto [itr, first] = users.try_emplace(rv.id);
			auto& user = itr->second;
			user.audioBuf.insert(user.audioBuf.end(), rv.audioFrames.begin(), rv.audioFrames.end());
			//user.audioBuf.push(rv.audioFrames.begin(), rv.audioFrames.end());
			set(user.share_audio, rv.faudio & faudio_share);
		}
	}
}

void ClientApp::ScreenCaptureEncode() {
	DEFER{
		[this]() {p_show.wait_threads.release();}
	};
	ScreenCapture capture;
	if (!capture.Initialize()) {
		std::cerr << "capture.Initialize() error\n";
		exit(1);
	}

	while (!capture.CaptureFrame());
	const int w = capture.Width() & ~1;
	const int h = capture.Height() & ~1;
	set(ui.video.encode.width, w);
	set(ui.video.encode.height, h);
	ui.video.encode.wait_wh.release();
	ST::H264Encoder encoder(w, h, ui.video.encode.fps, ui.video.encode.bitrate);

	auto last_time = std::chrono::steady_clock::now();
	while (!p_show.ended() && !clientClosed()) {
		if (!capture.CaptureFrame()) {
			continue;
		}
		auto& rgba = capture.GetBuffer();
		if (rgba.empty()) {
			continue;
		}

		const auto target_interval = std::chrono::duration_cast<std::chrono::steady_clock::duration>(
			std::chrono::duration<boost::float64_t>(1.0 / get(ui.send.fps))
		);
		auto next_frame = last_time + target_interval;
		std::this_thread::sleep_until(next_frame);
		last_time = next_frame;

		bool share_audio = get(ui.send.share_audio);
		bool share_video = get(ui.send.share_video);

		encoder.Reset(w, h, ui.video.encode.width, ui.video.encode.height, ui.video.encode.fps, ui.video.encode.bitrate);
		set(ui.video.encode.width, encoder.Width());
		set(ui.video.encode.height, encoder.Height());

		auto pkts = encoder.EncodeFrame(rgba);
		for(auto& pkt: pkts){
			send_screen_packets.push(std::move(pkt));
		}
	}
}

void ClientApp::ScreenDecode() {
	DEFER{ [this]() {
		p_show.wait_threads.release();
	} };
	H264Decoder decoder;
	std::vector<std::vector<uint8_t>> pkts(recv_screen_packets_count);
	while (!p_show.ended() && !clientClosed()) {
		const size_t pkts_count = recv_screen_packets.pop(pkts.data(), recv_screen_packets_count);
		for (size_t i = 0;i < pkts_count;++i) {
			auto frames = decoder.DecodePacket(pkts[i]);
			for (auto& frame : frames) {
				auto frame_ptr = std::make_shared<ST::DecodedFrame>(std::move(frame));
				if (ui.room_user.record_video) {
					if (mtx_videoRecord.try_lock_shared()) {
						DEFER([this]() { mtx_videoRecord.unlock_shared(); });
						if (videoRecordFrame[1 ^ videoRecordFrameRecording].images.empty()) {
							videoRecordFrame[1 ^ videoRecordFrameRecording].images.push_back(frame_ptr);
							videoRecordFrame[1 ^ videoRecordFrameRecording].videoPtsUs = static_cast<int64_t>(videoRecordTimer.microseconds());
						}
					}
				}
				total_video_frames_v1.push(frame_ptr);
			}
		}
	}
}

// 生成 "record/2026-10-24_143052.mp4"
static inline std::string makeRecordPath() {
	using namespace std::chrono;
	auto now = system_clock::now();
	auto t = floor<seconds>(now);
	auto zt = zoned_time{ current_zone(), t };     // 本地时区
	auto local = zt.get_local_time();
	auto ymd = year_month_day{ floor<days>(local) };
	auto tod = hh_mm_ss<seconds>{ local - floor<days>(local) };

	std::string path = std::format("record/video-{:04}-{:02}-{:02}_{:02}-{:02}-{:02}.mp4",
		int(ymd.year()), unsigned(ymd.month()), unsigned(ymd.day()),
		tod.hours().count(), tod.minutes().count(), tod.seconds().count());

	// 顺手确保目录存在
	std::error_code ec;
	std::filesystem::create_directories("record", ec);
	return path;
}

void ClientApp::initVideoRecord() {
	videoRecordTimer.restart();
	recordAudioSamples = 0;
}

void ClientApp::videoRecord() {
	auto last_time = std::chrono::steady_clock::now();
	while (!get(ui.room_user.record_video));
	while (!p_show.ended() && !clientClosed() && get(ui.room_user.record_video)) {
		const auto target_interval = std::chrono::duration_cast<std::chrono::steady_clock::duration>(
			std::chrono::duration<boost::float64_t>(1.0 / videoRecorder.videoFps())
		);
		auto next_frame = last_time + target_interval;
		std::this_thread::sleep_until(next_frame);
		last_time = next_frame;

		{
			std::lock_guard lock(mtx_videoRecord);
			videoRecordFrameRecording ^= 1;
		}
		videoRecorder.addFramesTimed(
			videoRecordFrame[videoRecordFrameRecording].images,
			videoRecordFrame[videoRecordFrameRecording].videoPtsUs,
			videoRecordFrame[videoRecordFrameRecording].audio,
			videoRecordFrame[videoRecordFrameRecording].channels,
			videoRecordFrame[videoRecordFrameRecording].sampleRate,
			videoRecordFrame[videoRecordFrameRecording].audioPtsUs
		);
		videoRecordFrame[videoRecordFrameRecording].restore();
	}
	videoRecorder.save(makeRecordPath());
	println("end!!!");
}

static inline void audioDataStandard(std::vector<float>& buf, const size_t samples) {
	auto max_it =
		std::ranges::max_element(
			buf.begin(),
			buf.begin() + samples,
			[](float v1, float v2) {
				return std::abs(v1) <
					std::abs(v2);
			}
		);


	if (max_it != buf.begin() + samples) {
		const float maxVal =
			std::abs(*max_it);

		if (maxVal > 1.0f) {

			std::ranges::for_each(
				buf.begin(),
				buf.begin() + samples,
				[maxVal](float& v) {
					v /= maxVal;
				}
			);
		}
	}
}

void ClientApp::audioMix()
{
	DEFER{
		[this]() { p_show.wait_threads.release(); }
	};

	//constexpr int sleep_ms = 10;
	//constexpr int target_fps = 1000 / sleep_ms;
	//const auto target_interval = std::chrono::duration_cast<std::chrono::steady_clock::duration>(
	//	std::chrono::duration<boost::float64_t>(1.0 / target_fps)
	//);

	//constexpr size_t samples = sleep_ms * audio::sampleRate / 1000 * audio::channels;

	std::vector<float> mixBuf{};
	std::vector<float> mixBufWithOutMe{};
	std::vector<float> getBuf{};

	util::Timer timer;

	timer.restart();
	while (!p_show.ended() && !clientClosed()) {
		std::this_thread::sleep_for(50ms);

		const int sleep_ms = static_cast<int>(timer.milliseconds());
		timer.restart();
		const size_t samples = sleep_ms * audio::sampleRate / 1000 * audio::channels;
		mixBuf.resize(samples);
		mixBufWithOutMe.resize(samples);
		getBuf.resize(samples, 0);

		std::fill(mixBufWithOutMe.begin(), mixBufWithOutMe.end(), 0.0f );
		std::fill(mixBuf.begin(), mixBuf.end(), 0.0f);

		size_t realSamples = 0;

		{
			std::lock_guard lock{ mtx_users };
			// 每轮 pop 前先修剪
			//const size_t target_watermark = audio::sampleRate * audio::channels / 5;   // 200ms
			//std::pair < const user::id_t, User>* self_user{};
			for (auto& user : users) {
				const size_t thisSamples = cbPop(user.second.audioBuf, getBuf.data(), samples);
				//const size_t thisSamples = user.second.audioBuf.pop( getBuf.data(), samples );
				realSamples = std::max( realSamples, thisSamples );
				bool audio_playing{ false };
				if (user.first != logger.id) {
					for (size_t i = 0; i < thisSamples; ++i) {
						audio_playing |= std::abs(getBuf[i]) > User::audio_playing_least;
						mixBufWithOutMe[i] += getBuf[i];
						mixBuf[i] += getBuf[i];
					}
				}
				// no self audio
				else {
					for (size_t i = 0; i < thisSamples; ++i) {
						audio_playing |= std::abs(getBuf[i]) > User::audio_playing_least;
						mixBuf[i] += getBuf[i];
					}
				}
				set(user.second.audio_playing, audio_playing);
			}
		}

		if (realSamples == 0) { continue; }

		audioDataStandard(mixBufWithOutMe, realSamples);
		audioDataStandard(mixBuf, realSamples);

		if (get(ui.room_user.record_video)) {
			if (mtx_videoRecord.try_lock_shared()) {
				DEFER([this]() { mtx_videoRecord.unlock_shared(); });
				auto& frame = videoRecordFrame[1 ^ videoRecordFrameRecording];
				const auto us = recordAudioSamples.fetch_add(static_cast<int64_t>(realSamples * 1000'000 / audio::sampleRate));
				if (frame.audio.empty()) {
					frame.audioPtsUs = static_cast<int64_t>(us);
				}
				frame.audio.insert(frame.audio.end(), mixBuf.begin(), mixBuf.begin() + realSamples);
			}
		}

		{
#if USE_ASR
			std::lock_guard lock(mtx_audioFramesLong);
			audioFramesLong.insert(audioFramesLong.end(), mixBuf.begin(), mixBuf.begin() + realSamples);
#endif
		}


#define LISTEN_MYSELF 1
		audioUser.pushFrames(
#if !LISTEN_MYSELF
			mixBufWithOutMe.data(),
#else
			mixBuf.data(),
#endif
			realSamples
		);
	}
}

void ClientApp::asrRecv()
{
	DEFER{
		[this]() {p_show.wait_threads.release();}
	};
	std::vector<float> audioBuf;
	while(!p_show.ended() && !clientClosed()) {
		std::this_thread::sleep_for(200ms);

		{
			std::lock_guard lock(mtx_audioFramesLong);
			audioBuf.resize(audioFramesLong.size());
			std::copy(audioFramesLong.begin(), audioFramesLong.end(), audioBuf.begin());
		}
		if (audioBuf.empty()) { continue; }


		int out_bytes = 0;
		 println( "asr.transcribe begin, " << "samples = " << audioBuf.size() << ", seconds = " << static_cast<boost::float64_t>( audioBuf.size() ) / 16000.0 );

#if USE_ASR
		 const char* str = plug.asr.transcribe( audioBuf.data(), static_cast<int>( audioBuf.size() ), &out_bytes );
#else
		 const char* str = nullptr;
#endif
		/*
		 * ========================================================
		 * 保存识别结果
		 * ========================================================
		 */
		if ( str ) {
			printf("got it\n");
			{
				std::lock_guard lock(mtx_audioFramesLong);
				audioFramesLong.clear();
			}
			{
				std::lock_guard lock(mtx_speechWords);
				speechWords.assign(str, out_bytes);
				printf("get: %s\n", speechWords.c_str());
			}
		} else if(speechWords.size() > audio::sampleRate * audio::channels * 20){
			printf("not yet\n");
			speechWords.clear();
		}
	}
}

void ClientApp::ShowPara::setEnd(bool ended, End showEnd) {
	set(m_ended, ended);
	m_showEnd = showEnd;
}

void ClientApp::ShowPara::restore() {
	set(m_ended, false);
	m_showEnd = End::Default;
}

void ClientApp::restoreAfterShow() {
	p_show.restore();
	users.clear();
	glfwSetWindowUserPointer(window->m_get, this);
	glfwSetWindowPosCallback(window->m_get, [](GLFWwindow* window, int xpos, int ypos) {
		auto user = static_cast<ClientApp*>(glfwGetWindowUserPointer(window));
		user->window->updatePos({ xpos, ypos });
		});
	glfwSetFramebufferSizeCallback(window->m_get, [](GLFWwindow* window, int width, int height) {
		auto user = static_cast<ClientApp*>(glfwGetWindowUserPointer(window));
		glViewport(0, 0, width, height);
		user->window->setViewport({ 0,0,width, height });
		});
}

void ClientApp::initBeforeShow() {
	set(ui.room_user.chosen_user, get(logger.id));
	{
		std::lock_guard lock2{ mtx_users };
		auto [itr, first] = users.try_emplace(get(ui.room_user.chosen_user));
		itr->second.name = logger.name;
	}
	

	videoRecordFrame[0].restore();
	videoRecordFrame[1].restore();
}

ClientApp::Page ClientApp::Show() {
	initBeforeShow();

	constexpr size_t thread_count = 11;

	DEFER{ [this, thread_count]() {
		client.Close();
		client_audio.Close();
		for (size_t i = 0;i < thread_count;++i) {
			p_show.wait_threads.acquire();
		}
		restoreAfterShow();
	}};

	std::jthread threads[] = {
		std::jthread{ &ClientApp::audioMix, this },
		std::jthread{ &ClientApp::Send, this },
		std::jthread{ &ClientApp::Receive, this },
		std::jthread{ &ClientApp::audioSend, this },
		std::jthread{ &ClientApp::audioRecv, this },
		std::jthread{ &ClientApp::asrRecv, this },
		std::jthread{ &ClientApp::ScreenCaptureEncode, this },
		std::jthread{ &ClientApp::ScreenDecode, this },
		std::jthread{ &ClientApp::CameraCaptureThread, this },
		std::jthread{ &ClientApp::CameraCaptureEncode, this },
		std::jthread{ &ClientApp::CameraDecode, this },
	};

	static_assert(thread_count == sizeof(threads) / sizeof(std::jthread));

	ui.video.encode.wait_wh.acquire();

	//assert(thread_count == threads.size());

	glfwSetWindowTitle(window->m_get, ("client: " + logger.name).c_str());
		
	struct imgStruct {
		float pos[3];
		float texCoords[2];
	};

	gl::Texture2D img(1, 1, { 0x33,0x33,0x33,0xFF }, gl::GpuTextureFmt::RGBA8, gl::TextureFmt::BGRA, 4);
	gl::Texture2D camTexture(1, 1, {0,0,0,0}, gl::GpuTextureFmt::RGBA8, gl::TextureFmt::BGRA, 4);
	std::vector<uint8_t> camPixelBuffer;
	ST::DecodedFrame cam_frame;

	std::unique_ptr<std::jthread> record_thread;

	int sc_width{};
	int sc_height{};
	{
		GLFWmonitor* monitor = glfwGetPrimaryMonitor();
		assert(monitor);
		const GLFWvidmode* mode = glfwGetVideoMode(monitor);
		assert(mode);
		sc_width = mode->width;
		sc_height = mode->height;
	}

	ui::MeetingUiState ui_state;	// 会议界面跨帧状态（弹窗开关/聊天输入等），每次进会议新建
	std::shared_ptr<ST::DecodedFrame> decodedFrame;


	auto last_time = std::chrono::steady_clock::now();
	auto renderDealing = [&]() {
		const auto target_interval = std::chrono::duration_cast<std::chrono::steady_clock::duration>(
			std::chrono::duration<boost::float64_t>(1.0 / get(ui.video.fps))
		);
		auto next_frame = last_time + target_interval;
		std::this_thread::sleep_until(next_frame);
		last_time = next_frame;

#if USE_IMGUI
		// Start the Dear ImGui frame
		ImGui_ImplOpenGL3_NewFrame();
		ImGui_ImplGlfw_NewFrame();
		ImGui::NewFrame();
#endif

		glClearColor(0.97f, 0.98f, 0.99f, 1.0f);
		glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

		DEFER{
			[this]() {window->swapBuffers();}
		};

#if USE_IMGUI
		const user::id_t target_id = get(ui.room_user.chosen_user);
		bool target_share_camera;
		{
			std::lock_guard lock(mtx_users);
			target_share_camera = users[target_id].share_camera;
		}
		if (!total_camera_frames.empty()) {
			total_camera_frames.pop(cam_frame);
		}
		int cam_w = cam_frame.width;
		int cam_h = cam_frame.height;
		auto& cam_data = cam_frame.rgba;
		if (cam_w > 0 && cam_h > 0 && cam_data.size() == cam_w * cam_h * 4) {
			camTexture.bindTo(0);
			camTexture.resize(nullptr, cam_w, cam_h, 4);
			camTexture.resetData(cam_frame.rgba, 4);
		}

		//组装只读快照，交给namespace ui渲染
		const bool is_host = isHost<true>();
		ui::MeetingUiData mdata{};
		mdata.is_host = is_host;
		mdata.share_camera = get(ui.send.share_camera);
		mdata.share_audio = get(ui.send.share_audio);
		mdata.share_video = get(ui.send.share_video);
		mdata.record_video = get(ui.room_user.record_video);
		mdata.room_id = logger.room_id;
		mdata.my_id = (uint64_t)get(logger.id);
		mdata.chosen_user = (uint64_t)get(ui.room_user.chosen_user);
		mdata.my_name = logger.name.c_str();
		std::snprintf(mdata.status_text, sizeof(mdata.status_text),
					  "FlexMeet · 房间 %u · %s", logger.room_id, logger.name.c_str());
		{
			std::lock_guard lock(mtx_users);
			for (const auto& u : users) {
				ui::MemberEntry me;
				me.id = (uint64_t)u.first;
				me.name = u.second.name;
				me.is_host = get(u.second.is_host);
				me.share_video = get(u.second.share_video);
				me.share_audio = get(u.second.share_audio);
				me.audio_playing = get(u.second.audio_playing);
				mdata.members.push_back(std::move(me));
			}
		}
		//聊天目标+消息
		mdata.chat_target_public = (get(ui.send.words_msg_target) == user::public_target);
		if (!mdata.chat_target_public) mdata.chat_target_id = (uint64_t)get(ui.send.words_msg_target);
		if (mdata.chat_target_public) {
			std::lock_guard lock{ ui.send.total_words_msg.mtx };
			for (const auto& m : ui.send.total_words_msg.buf) mdata.chat_messages.push_back({ "", m, false });
		} else {
			std::lock_guard lock(mtx_users);
			auto& msgs = users[get(ui.send.words_msg_target)].total_words_msg;
			for (const auto& m : msgs.buf) mdata.chat_messages.push_back({ "", m, false });
		}
		//设置参数
		mdata.real_fps = get(ui.send.real_fps);
		mdata.send_fps = get(ui.send.fps);
		mdata.render_fps = get(ui.video.fps);
		mdata.enc_fps = get(ui.video.encode.fps);
		mdata.bitrate = get(ui.video.encode.bitrate);
		mdata.enc_width = get(ui.video.encode.width);
		mdata.enc_height = get(ui.video.encode.height);
		mdata.sc_width = sc_width;
		mdata.sc_height = sc_height;
		mdata.room_passwd = get(ui.room_user.host.room_passwd);
		mdata.mute_all_keep = get(ui.room_user.host.mute_all_keep);
		{ std::lock_guard lock(mtx_speechWords); mdata.speech_text = speechWords.c_str(); }
		//主画面是否有帧
		bool have_main_frame;
		{
			std::lock_guard lock(mtx_users);
			have_main_frame = users[get(ui.room_user.chosen_user)].share_video;
		}

		//namespace ui 渲染整个会议界面
		const auto main_img_size = img.imgSize();   // glm::vec2 -> ImVec2
		ui::MeetingUiResult mr = ui::RenderMeeting(mdata, ui_state,
			img.id(), ImVec2(main_img_size.x, main_img_size.y), have_main_frame,
			camTexture.id(), cam_w, cam_h, target_share_camera);

		//============ 处理界面动作（更新业务状态） ============
		switch (mr.action) {
		case ui::MeetingUiAction::ToggleChat:     ui_state.show_chat = !ui_state.show_chat; break;
		case ui::MeetingUiAction::ToggleMembers:  ui_state.show_members = !ui_state.show_members; break;
		case ui::MeetingUiAction::ToggleSettings: ui_state.show_settings = !ui_state.show_settings; break;
		case ui::MeetingUiAction::ToggleHost:     ui_state.show_host = !ui_state.show_host; break;
		case ui::MeetingUiAction::ToggleCamera:  { bool v = get(ui.send.share_camera); set(ui.send.share_camera, !v); } break;
		case ui::MeetingUiAction::ToggleAudio:   { bool v = get(ui.send.share_audio); set(ui.send.share_audio, !v); } break;
		case ui::MeetingUiAction::ToggleScreen:  { bool v = get(ui.send.share_video); set(ui.send.share_video, !v); } break;
		case ui::MeetingUiAction::Exit:          p_show.setEnd(true, ShowPara::End::Return); break;
		case ui::MeetingUiAction::SelectUser:    set(ui.room_user.chosen_user, (user::id_t)mr.id); break;
		case ui::MeetingUiAction::KickOff:       set(ui.room_user.host.wanna_kick_off, (user::id_t)mr.id); break;
		case ui::MeetingUiAction::TransferHost:  set(ui.room_user.host.transfer_host, (user::id_t)mr.id); break;
		case ui::MeetingUiAction::ChatSetPublic: set(ui.send.words_msg_target, user::public_target); break;
		case ui::MeetingUiAction::ChatSetUser:   set(ui.send.words_msg_target, (user::id_t)mr.id); break;
		case ui::MeetingUiAction::ChatSend: {
			if (!mr.text.empty()) {
				std::lock_guard lock(ui.send.words_msg.mtx);
				const size_t len = std::min(mr.text.size(), sizeof(ui.send.words_msg.buf) - 1);
				memcpy(ui.send.words_msg.buf, mr.text.c_str(), len);
				ui.send.words_msg.buf[len] = '\0';
				ui_state.chat_input.clear();
				ui_state.chat_autofocus = true;   // 发送后光标回输入框
			}
		} break;
		case ui::MeetingUiAction::MuteAllOnce:     set(ui.room_user.host.mute_all_once, true); break;
		case ui::MeetingUiAction::ToggleMuteAllKeep: { bool v = get(ui.room_user.host.mute_all_keep); set(ui.room_user.host.mute_all_keep, !v); } break;
		case ui::MeetingUiAction::SetRoomPasswd:   set(ui.room_user.host.set_room_passwd, mr.value); set(ui.room_user.host.room_passwd, mr.value); break;
		case ui::MeetingUiAction::Rename: {
			if (!mr.text.empty()) {
				std::lock_guard lock(logger.mtx_name);
				logger.name = mr.text;
				glfwSetWindowTitle(window->m_get, ("client: " + logger.name).c_str());
			}
		} break;
		case ui::MeetingUiAction::ToggleRecord: {
			bool rv = get(ui.room_user.record_video);
			bool nv = !rv;
			if (!rv && nv) { initVideoRecord(); record_thread = std::make_unique<std::jthread>(&ClientApp::videoRecord, this); }
			set(ui.room_user.record_video, nv);
		} break;
		case ui::MeetingUiAction::SetSendFps:   set(ui.send.fps, mr.dvalue); break;
		case ui::MeetingUiAction::SetRenderFps: set(ui.video.fps, mr.dvalue); break;
		case ui::MeetingUiAction::SetEncFps:    set(ui.video.encode.fps, mr.ivalue); break;
		case ui::MeetingUiAction::SetBitrate:   set(ui.video.encode.bitrate, mr.ivalue); break;
		case ui::MeetingUiAction::SetWidth:     set(ui.video.encode.width, (uint32_t)mr.ivalue); break;
		case ui::MeetingUiAction::SetHeight:    set(ui.video.encode.height, (uint32_t)mr.ivalue); break;
		default: break;
		}

// Rendering
		ImGui::Render();
		ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
#if USE_IMGUI_VIEWPORT
		{
			GLFWwindow* backup = glfwGetCurrentContext();
			ImGui::UpdatePlatformWindows();
			ImGui::RenderPlatformWindowsDefault();
			glfwMakeContextCurrent(backup);   // 恢复主上下文
		}
#endif// USE_IMGUI_VIEWPORT

		ui_state.d_time += 1 / (boost::float64_t)ImGui::GetIO().Framerate;
#endif

		std::this_thread::sleep_for(std::chrono::milliseconds(SLEEP_TIME));

		if (!total_video_frames_v1.empty()) {
			total_video_frames_v1.pop(decodedFrame);
		}

		int width{};
		int height{};
		std::vector<uint8_t>* data{};

		if (decodedFrame) [[likely]] {
			width = decodedFrame->width;
			height = decodedFrame->height;
			data = &decodedFrame->rgba;
		}

		if (decodedFrame && width > 0 && height > 0 && data->size() == (size_t)width * height * 4) {
			bool share_video;
			{
				std::lock_guard lock(mtx_users);
				share_video = users[get(ui.room_user.chosen_user)].share_video;
			}

			img.bindTo(0);

			if (share_video) {
				img.resize(nullptr, width, height, 4);
				img.resetData(*data, 4);
			}
			else {
				img.resize(nullptr, 1, 1, 4);
				img.resetData({ 0,0,0,0 }, 4);
			}
		}
	};

	any_usage = &renderDealing;
	using renderFuncType = decltype(renderDealing);
	glfwSetWindowUserPointer(window->m_get, this);
	glfwSetWindowPosCallback(window->m_get, [](GLFWwindow* window, int xpos, int ypos) {
		auto user = static_cast<ClientApp*>(glfwGetWindowUserPointer(window));
		user->window->updatePos({ xpos, ypos });
		auto renderDealing = *static_cast<renderFuncType*>(user->any_usage);
		renderDealing();
		});
	glfwSetFramebufferSizeCallback(window->m_get, [](GLFWwindow* window, int width, int height) {
		auto user = static_cast<ClientApp*>(glfwGetWindowUserPointer(window));
		glViewport(0, 0, width, height);
		user->window->setViewport({ 0,0,width, height });
		auto renderDealing = *static_cast<renderFuncType*>(user->any_usage);
		renderDealing();
		});
	while (!p_show.ended() && !clientClosed()) {
		if (window->shouldClose()) [[unlikely]] { 
			p_show.setEnd(true, ShowPara::End::Default); 
			set(close_signal, true);  
			return Page::Tmp; 
		}
		glfwPollEvents();
		renderDealing();
	}

	println("show ended");
	// 先关闭网络连接，解除收发线程的阻塞（否则下面 join 线程会一直等 recv，界面卡死无响应）
	client.Close();
	client_audio.Close();
	// 结束会议后复位共享状态全关，并释放摄像头资源
	set(ui.send.share_camera, false);
	set(ui.send.share_audio, false);
	set(ui.send.share_video, false);
	EnableCamera(false);
	switch (p_show.showEnd()) {
	case ShowPara::End::clientClosed:
		return makeTmp("clientClosed", "your tcp socket closed in the middle.", Page::connectToServer);
		break;
	case ShowPara::End::kickOff:
		return makeTmp("kickOff", "you are kicked off by the room host.", Page::connectToServer);
		break;
	case ShowPara::End::Return:
		return Page::connectToServer;
		break;
	default:
		assert(false);
	}
	return Page::Tmp;
}

ClientApp::Page ClientApp::Tmp() {
	for (;;) {
		if (window->shouldClose()) { set(close_signal, true); return Page::Tmp; }
		PageRenderGuard pageRenderGuard{ this, p_tmp.title.c_str(), 20};
		bool back = false;
		ui::beginFullScreenWindow("##tmp_bg", IM_COL32(255, 255, 255, 255));
		ui::CardBegin("##tmp_card", ImVec2(0, 0));
		{
			ui::Title(p_tmp.title.c_str());
			ui::CenteredText(p_tmp.content.c_str());
			ImGui::Spacing();
			if (ui::PrimaryButton("返回", ImVec2(-FLT_MIN, 42))) back = true;
		}
		ui::CardEnd();
		ui::endFullScreenWindow();
		if (back) break;
	}
	return p_tmp.back;
}

ClientApp::Page ClientApp::makeTmp(std::string title, std::string content, Page back) {
	p_tmp.title = std::move(title);
	p_tmp.content = std::move(content);
	p_tmp.back = back;
	return Page::Tmp;
}

void ClientApp::pageRenderBegin(const char* title, int sleepTime) {
	std::this_thread::sleep_for(std::chrono::milliseconds(sleepTime));
	glfwPollEvents();
#if USE_IMGUI
	// Start the Dear ImGui frame
	ImGui_ImplOpenGL3_NewFrame();
	ImGui_ImplGlfw_NewFrame();
	ImGui::NewFrame();
#endif

	// 浅色背景（原来深灰 0.1）
	glClearColor(0.97f, 0.98f, 0.99f, 1.0f);
	glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
}

void ClientApp::pageRenderEnd() {
#if USE_IMGUI
	// Rendering
	ImGui::Render();
	ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
#if	USE_IMGUI_VIEWPORT
	GLFWwindow* backup = glfwGetCurrentContext();
	ImGui::UpdatePlatformWindows();
	ImGui::RenderPlatformWindowsDefault();
	glfwMakeContextCurrent(backup);   // 恢复主上下文
#endif// USE_IMGUI_VIEWPORT
#endif	
	window->swapBuffers();
}

ClientApp::Page ClientApp::chooseMode() {
	user::id_t get_id;
	bool first{ true };
	const char* connect_err = nullptr;   // 连接/建房/进房错误提示
	bool mode_create = true;             // true=创建会议 false=加入会议
	char room_buf[16]{};
	bool room_editing = false;
	char passwd_buf[16]{};
	bool passwd_editing = false;
	char port_buf[16]{};
	bool port_editing = false;
	for (;;) {
		client = net::tcp::Client{ net::tcp::Ip::v4 };
		client_audio = net::tcp::Client{ net::tcp::Ip::v4 };
		bool do_connect = false;
		for (;;) {
			if (window->shouldClose()) { set(close_signal, true); return Page::Tmp; }
			PageRenderGuard pageRenderGuard{ this, "join room", 20 };
			int action = 0;   // 0 = 无动作；1 = 确认；2 = 返回登录
			ui::beginFullScreenWindow("##join_bg", IM_COL32(255, 255, 255, 255));
			ui::CardBegin("##join_card", ImVec2(0, 0));
			{
				ui::CenteredText("加入 / 创建会议");
				ImGui::Spacing();
				ImGui::Separator();
				ImGui::Spacing();
				// 顶部：创建会议 / 加入会议 / 返回登录 三个按钮横排
				const float avail_w = ImGui::GetContentRegionAvail().x;
				const float top_btn_w = (avail_w - 20.0f) / 3.0f;
				if (ui::ToggleButton(mode_create, "创建会议", ImVec2(top_btn_w, 42))) {
					mode_create = true;
					room_editing = passwd_editing = false;
				}
				ImGui::SameLine(0.0f, 10.0f);
				if (ui::ToggleButton(!mode_create, "加入会议", ImVec2(top_btn_w, 42))) {
					mode_create = false;
					room_editing = passwd_editing = false;
				}
				ImGui::SameLine(0.0f, 10.0f);
				// 返回登录：加浅灰色边框
				ImGui::PushStyleColor(ImGuiCol_Border, IM_COL32(209, 213, 219, 255));
				ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 1.0f);
				if (ui::GhostButton("返回登录", ImVec2(top_btn_w, 42))) action = 2;
				ImGui::PopStyleVar();
				ImGui::PopStyleColor();
				ImGui::Spacing();
				ImGui::Spacing();
				// 下方：左右两栏（左：房间号/密码/姓名；右：IP/端口/进入）
				ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, ImVec2(24, 4));
				if (ImGui::BeginTable("##join_form", 2,
									  ImGuiTableFlags_SizingFixedFit))
				{
					ImGui::TableSetupColumn("##col_left", ImGuiTableColumnFlags_WidthStretch);
					ImGui::TableSetupColumn("##col_right", ImGuiTableColumnFlags_WidthFixed, 220.0f);
					ImGui::TableNextRow();
					ImGui::TableSetColumnIndex(0);
					{
						// 房间号：创建模式锁定，加入模式可输入
						if (mode_create) {
							ui::TextMuted("房间号");
							ImGui::SetNextItemWidth(-FLT_MIN);
							char auto_room[64];
							std::snprintf(auto_room, sizeof(auto_room), "创建时无需输入房间号");
							ImGui::BeginDisabled();
							ImGui::InputText("##room_auto", auto_room, sizeof(auto_room));
							ImGui::EndDisabled();
						} else {
							ui::LabeledNumInput("房间号（1 ~ 4294967295）", p3.room_id,
												room::invalid_id, 0xFFFFFFFFu,
												room_buf, sizeof(room_buf), room_editing);
						}
						// 会议密码：创建用 p2.passwd，加入用 p3.passwd
						if (mode_create) {
							ui::LabeledNumInput("会议密码（1 ~ 4294967295）", p2.passwd,
												Room::invalid_passwd, 0xFFFFFFFFu,
												passwd_buf, sizeof(passwd_buf), passwd_editing);
						} else {
							ui::LabeledNumInput("会议密码（1 ~ 4294967295）", p3.passwd,
												Room::invalid_passwd, 0xFFFFFFFFu,
												passwd_buf, sizeof(passwd_buf), passwd_editing);
						}
						// 姓名（连接服务器必需）
						ui::LabeledInput("姓名", p1.name, sizeof(p1.name), ImGuiInputTextFlags_CharsNoBlank);
						// 错误 / 提示
						ImGui::Spacing();
						if (connect_err) ui::TextMuted("%s", connect_err);
						else if (!first) ui::TextMuted("连接服务器失败，请重试");
					}
					ImGui::TableSetColumnIndex(1);
					{
						// 服务器 IP
						ui::LabeledInput("服务器 IP", p1.ipv4, sizeof(p1.ipv4));
						// 服务器端口
						ui::TextMuted("服务器端口");
						if (!port_editing) {
							if (p1.port == p1.invalid_port) port_buf[0] = '\0';
							else std::snprintf(port_buf, sizeof(port_buf), "%u", p1.port);
						}
						ImGui::SetNextItemWidth(-FLT_MIN);
						if (ImGui::InputText("##port", port_buf, sizeof(port_buf),
												 ImGuiInputTextFlags_CharsDecimal)) {
							char* end = nullptr;
							const unsigned long r = std::strtoul(port_buf, &end, 10);
							if (end != port_buf && *end == '\0' && r <= 65535u) {
								p1.port = static_cast<uint16_t>(r);
							} else {
								p1.port = p1.invalid_port;
							}
						}
						if (ImGui::IsItemDeactivated()) port_editing = false;
						else if (ImGui::IsItemActive()) port_editing = true;
						ImGui::Spacing();
						ImGui::Spacing();
						// 进入
						if (ui::PrimaryButton("进入", ImVec2(-FLT_MIN, 42))) {
							bool ok = true;
							if (strlen(p1.name) == 0)                            { connect_err = "姓名不能为空"; ok = false; }
							if (p1.port == p1.invalid_port)                     { connect_err = "端口无效（应为非 0 数字）"; ok = false; }
							if (mode_create && p2.passwd == Room::invalid_passwd)      { connect_err = "创建会议需要设置会议密码"; ok = false; }
							if (!mode_create && p3.room_id == room::invalid_id)        { connect_err = "房间号无效（1~4294967295）"; ok = false; }
							if (!mode_create && p3.passwd == Room::invalid_passwd)     { connect_err = "加入会议需要会议密码"; ok = false; }
							if (ok) action = 1;
						}
					}
					ImGui::EndTable();
				}
				ImGui::PopStyleVar();
			}
			ui::CardEnd();
			ui::endFullScreenWindow();

			if (action == 1) { do_connect = true; break; }
			if (action == 2) return Page::connectToServer;
		}
		if (!do_connect) continue;

		//连接服务器
		bool sync_connection;
		if (client.ConnectTo(net::tcp::Ip::v4, p1.ipv4, p1.port) &&
			client.Send(connect_user) &&
			client.ReceiveBy(get_id) &&

			client_audio.ConnectTo(net::tcp::Ip::v4, p1.ipv4, p1.port) &&
			client_audio.Send(connect_audio) &&
			client_audio.Send(get_id) &&
			client_audio.ReceiveBy(sync_connection) &&
			client.Send(sync_connection)
		) {
			println(p1.ipv4);
			println(p1.port);
			println("connected to server successfully");
		} else {
			println("connected to server failed");
			first = false;
			connect_err = nullptr;//"连接失败"提示
			continue;
		}

		logger.name = p1.name;
		set(logger.id, get_id);
		println("id: " << logger.id);

		// ---- 创建会议 ----
		if (mode_create) {
			logger.room_id = room::invalid_id;
			logger.passwd = p2.passwd;
			client.Send(false);
			client.Send(choice_make_room);
			client.Send(false);
			client.Send(logger.passwd);
			uint32_t room_id0{};
			if (!client.ReceiveBy(room_id0)) {
				connect_err = "创建会议失败（服务器无响应）";
				continue;
			}
			if (room_id0 == Room::invalid_passwd) {
				connect_err = "音频连接错误，请稍后重试";
				continue;
			}
			logger.room_id = room_id0;
			return Page::Show;
		}

		// ---- 加入会议 ----
		logger.room_id = room::invalid_id;
		logger.passwd = p3.passwd;
		client.Send(false);
		client.Send(choice_enter_room);
		client.Send(false);
		client.Send(p3.room_id);
		client.Send(p3.passwd);
		bool room_id_ok{};
		if (!client.ReceiveBy(room_id_ok))	{ connect_err = "加入会议失败（服务器无响应）"; continue; }
		if (!room_id_ok)					{ connect_err = "房间号不存在"; continue; }
		bool passwd_ok{};
		if (!client.ReceiveBy(passwd_ok))	{ connect_err = "加入会议失败（服务器无响应）"; continue; }
		if (!passwd_ok)						{ connect_err = "会议密码错误"; continue; }
		bool enter_ok{};
		if (!client.ReceiveBy(enter_ok))	{ connect_err = "加入会议失败（服务器无响应）"; continue; }
		if (!enter_ok)						{ connect_err = "会议已结束或已被清空"; continue; }
		logger.passwd = p3.passwd;
		logger.room_id = p3.room_id;
		return Page::Show;
	}
	return Page::Tmp;
}


ClientApp::Page ClientApp::connectToServer() {
	// 登录页
	for (;;) {
		if (window->shouldClose()) { set(close_signal, true); return Page::Tmp; }
		PageRenderGuard pageRenderGuard{ this, "login", 20 };
		bool go = false;
		ui::beginFullScreenWindow("##login_bg", IM_COL32(255, 255, 255, 255));
		ui::CardBegin("##login_card", ImVec2(0, 0));
		{
			ui::Title("FlexMeet");
			ui::CenteredText("屏幕共享·语音会议客户端");
			ImGui::Spacing(); ImGui::Spacing(); ImGui::Spacing(); ImGui::Spacing();
			const float bw = 300.0f;
			if (ui::PrimaryButton("登录", ImVec2(bw, 48))) { go = true; }
			ImGui::Spacing();
			if (ui::OutlineButton("注册", ImVec2(bw, 48))) { go = true; }
			ImGui::Spacing();
			if (ui::GhostButton("游客进入", ImVec2(bw, 48))) { go = true; }
			ImGui::Spacing(); ImGui::Spacing(); ImGui::Spacing(); ImGui::Spacing();
			ui::CenteredText("免登录/注册，以游客身份进入");
		}
		ui::CardEnd();
		ui::endFullScreenWindow();
		if (go) break;
	}
	// 连接服务器、加入/创建都在 chooseMode（加入/创建会议页）完成
	return Page::chooseMode;
}

void ClientApp::run() {
#ifdef NDEBUG
	av_log_set_level(AV_LOG_ERROR); // ffmpeg log
#endif//NDEBUG

	while (!get(close_signal)) {
		switch (page) {
		case Page::connectToServer: page = connectToServer(); break;
		case Page::chooseMode: page = chooseMode(); break;
		case Page::Show: page = Show(); break;
		case Page::Tmp: page = Tmp(); break;
		}
	}

}

ClientApp::ClientApp() {

#ifdef _WIN32
	timeBeginPeriod(1);   // ClientApp::App() 里，配合 ClientApp::~App() 的 timeEndPeriod(1)
#endif


#if USE_IMGUI
	main_scale = ImGui_ImplGlfw_GetContentScaleForMonitor(glfwGetPrimaryMonitor()); // Valid on GLFW 3.3+ only
	// Setup Dear ImGui context
	IMGUI_CHECKVERSION();
	ImGui::CreateContext();
	//SetImGuiContext(ImGui::GetCurrentContext());
	io = &ImGui::GetIO();
	io->ConfigFlags =
#if USE_IMGUI_VIEWPORT
		ImGuiConfigFlags_ViewportsEnable |
#endif// USE_IMGUI_VIEWPORT
		ImGuiConfigFlags_DockingEnable |
		ImGuiConfigFlags_NavEnableKeyboard |     // Enable Keyboard Controls
		ImGuiConfigFlags_NavEnableGamepad;      // Enable Gamepad Controls


	style = &ImGui::GetStyle();
	ui::applyLightTheme(*style);    // 浅色主题（白底 + 蓝色主按钮）

	// Setup scaling
	style->ScaleAllSizes(main_scale);        // Bake a fixed style scale. (until we have a solution for dynamic style scaling, changing this requires resetting Style + calling this again)
	style->FontScaleDpi = main_scale;        // Set initial font scale. (in docking branch: using io.ConfigDpiScaleFonts=true automatically overrides this for every window depending on the current monitor)

	ImFontConfig fontConfig{};

	fontConfig.OversampleH = 2;
	fontConfig.OversampleV = 2;

	//io.Fonts->Clear();
	//io->Fonts->AddFontFromFileTTF("font/MapleMonoNL-CN-Regular.ttf", 15.0f, &fontConfig, io->Fonts->GetGlyphRangesChineseFull());
	io->Fonts->AddFontFromFileTTF(FONT_CJK_PATH, 15.0f, &fontConfig, io->Fonts->GetGlyphRangesChineseFull());
	//io.Fonts->Build();
	//io.Fonts->AddFontFromFileTTF("font/msyh.ttc", 15.0f, nullptr, io.Fonts->GetGlyphRangesChineseFull());

	// Setup Platform/Renderer backends
	ImGui_ImplGlfw_InitForOpenGL(window->m_get, true);
	ImGui_ImplOpenGL3_Init("#version 330");
#endif

	bool ret{};
	ret = plug.asr.loader.load("plugin/plugin_ASR.dll");
	assert(ret);
	plug.asr.loader.get(plug.asr.init, plugin::name::asrInit);
	plug.asr.loader.get(plug.asr.transcribe, plugin::name::asrTranscribe);
	plug.asr.loader.get(plug.asr.free, plugin::name::asrFree);
	ret = plug.asr.init("plugin/ggml-tiny.bin") == 0;
	assert(ret);


	loadUiState();
}

ClientApp::~ClientApp() {
	m_cameraCapture.Close();

	storeUiState();

	plug.asr.free();

#if USE_IMGUI

	// Cleanup
	ImGui::DestroyPlatformWindows();
	ImGui_ImplOpenGL3_Shutdown();
	ImGui_ImplGlfw_Shutdown();
	ImGui::DestroyContext();
#endif

#ifndef NDEBUG
	println("end ok(press enter to finish)");
	//(void)getchar();
#endif

#ifdef _WIN32
	timeEndPeriod(1);   // ClientApp::App() 里，配合 ClientApp::~App() 的 timeEndPeriod(1)
#endif
}

int main() {
	auto app = std::make_unique<ClientApp>();
	app->run();
}
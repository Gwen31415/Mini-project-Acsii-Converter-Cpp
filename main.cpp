#include <iostream>
#include <fstream>
#include <memory>
#include <nlohmann/json.hpp>
#include <opencv2/opencv.hpp>
#include <opencv2/freetype.hpp>

std::vector<std::string> split(const std::string &string, char delim) {
    std::stringstream sstream(string);
    std::vector<std::string> result;
    std::string item;
    while (std::getline(sstream, item, delim)) {
        result.push_back(item);
    }
    return result;
}

std::string get_filename_without_type(const std::string& path) {
    std::vector<std::string> file = split(path, '.');
    file.erase(file.end() - 1);
    std::string file_name;
    for (const std::string& part: file) {
        file_name += part;
    }
    return file_name;
}

int main(int argc, char** argv) {

    std::ifstream config_file("config.json");
    nlohmann::json config = nlohmann::json::parse( config_file);

    std::vector<std::string> palette = config["palette"];

    cv::Ptr<cv::freetype::FreeType2> freetype = cv::freetype::createFreeType2();
    freetype->loadFontData("resources/fonts/DejaVuSansMono.ttf", 0);

    if (argc != 2) {
        std::cout << "Usage: " << argv[0] << " <FilePath>" << std::endl;
        return -1;
    }

    cv::Mat content = cv::imread(argv[1], cv::IMREAD_COLOR);

    if (!content.data) {
        std::cout << "Could not open or find the image" << std::endl;
        return -1;
    }

    ///

    float ratio_width = std::max(static_cast<float>(config["font_size"][0]) * static_cast<float>(config["ratio"]), 1.0f);
    float ratio_height = std::max(static_cast<float>(config["font_size"][1]) * static_cast<float>(config["ratio"]), 1.0f);


    int cols_count = static_cast<int>(static_cast<float>(content.cols) / ratio_width) ;
    int rows_count = static_cast<int>(static_cast<float>(content.rows) / ratio_height) ;

    cv::Mat resized_content = cv::Mat(rows_count, cols_count, CV_8UC3);
    cv::resize(content, resized_content, cv::Size(cols_count, rows_count));


    cv::Mat output(
        cv::Size(
            resized_content.cols*static_cast<int>(config["font_size"][0]),
            resized_content.rows*static_cast<int>(config["font_size"][1])),
        CV_8UC3);

    output.setTo(cv::Scalar::all(0));

    std::string new_filename(get_filename_without_type(argv[1])+'_'+std::to_string(output.cols)+'x'+std::to_string(output.rows)+'_'+"acsii");

    std::ofstream output_txt_file;

    if (config["txt_file"]) {
        output_txt_file = std::ofstream(new_filename + ".txt");
    }

    int last_percent = -1;
    int percent;

    for (int row = 0; row < rows_count; row++) {
        for (int col = 0; col < cols_count; col++) {
            auto pixel = resized_content.at<cv::Vec3b>(row, col);

            u_int index = std::min(static_cast<int>(round(static_cast<float>(pixel[0]+pixel[1]+pixel[2]) / 765.0f * static_cast<float>(config["palette"].size()))),static_cast<int>(config["palette"].size())-1);

            freetype->putText(
                output,
                config["palette"].at(index),
                cv::Point(
                    col*static_cast<int>(config["font_size"][0]),
                    row*static_cast<int>(config["font_size"][1])),
                config["font_size"][1],
                cv::Scalar::all(255),
                -1,
                cv::LINE_AA,
                false
                );

            if (config["txt_file"]) {
                output_txt_file << config["palette"].at(index);
            }
        }
        if (config["txt_file"]) {
            output_txt_file << "\n";
        }

        percent = static_cast<int>((static_cast<float>(row) / static_cast<float>(rows_count)) * 100);
        if (percent > last_percent) {
            std::cout << "\r" << "Processing : " << percent << "%" << std::flush;
            last_percent = percent;
        }
    }

    // for (const std::string& character: palette) {
    //     if (character != " ") {
    //         cv::Size character_size = freetype->getTextSize(character,config["font_size"][1],1,nullptr);
    //         std::cout << character << " : " << character_size.width << "x" << character_size.height << std::endl;
    //
    //         cv::Mat character_img(cv::Size(config["font_size"][0],config["font_size"][1]),CV_8UC3);
    //         character_img.setTo(cv::Scalar::all(0));
    //         freetype->putText(character_img, character,cv::Point(0,0),config["font_size"][1],cv::Scalar(255,255,255),-1,cv::LINE_AA,false);
    //         std::string file_name = "resources/letters/" + character + ".jpg";
    //         cv::imwrite(file_name,character_img);
    //     }
    // }

    ///

    if (!cv::imwrite(new_filename + ".png", output)) {
        std::cout << "Could save the file" << std::endl;
    }

    return 0;
}